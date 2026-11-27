#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace unpeu;

UnPeuProcessor::UnPeuProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "UNPEU", params::createLayout())
{
    const juce::String ids[] = { ID::gain, ID::detail, ID::knee, ID::out, ID::algo, ID::os, ID::delta, ID::ceiling, ID::mix,
                                 ID::punch, ID::asym, ID::emph, ID::link, ID::dmode, ID::dfreq, ID::dspeed, ID::steal,
                                 ID::osfilter, ID::safety, ID::dc, ID::match, ID::stime, ID::stereo };
    for (int i = 0; i < P_COUNT; ++i) p[i] = apvts.getRawParameterValue (ids[i]);

    published.in.assign (kScopeMax, 0.0f);
    published.out.assign (kScopeMax, 0.0f);
}

bool UnPeuProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
    return o == l.getMainInputChannelSet();
}

void UnPeuProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (16, juce::jmin (samplesPerBlock, 1024));

    for (int f = 0; f < 2; ++f)
        for (int i = 1; i < 4; ++i)
        {
            oversamplers[f][i] = std::make_unique<juce::dsp::Oversampling<float>> (
                2, (size_t) i,
                f == 0 ? juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple
                       : juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
                true, false);
            oversamplers[f][i]->initProcessing ((size_t) maxBlock);
        }

    lookBase = juce::jmax (1, juce::roundToInt (0.0005 * sr));
    for (auto& c : ch)
    {
        c.dl.init (4096); c.dh.init (4096); c.draw.init (4096);
        c.hmax.init (4096);
    }

    dryDelay.prepare ({ sr, (juce::uint32) maxBlock, 2 });
    dryBuf.setSize (2, maxBlock);
    vGain.assign ((size_t) maxBlock, 1.0f); vDetail = vGain; vKnee = vGain; vCeil = vGain;

    for (auto* s : { &sGain, &sDetail, &sKnee, &sCeil, &sOut, &sMix }) s->reset (sr, 0.03);
    sGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p[P_GAIN]->load()));
    sDetail.setCurrentAndTargetValue (p[P_DETAIL]->load() * 0.01f);
    sKnee.setCurrentAndTargetValue (p[P_KNEE]->load() * 0.01f);
    sCeil.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p[P_CEIL]->load()));
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p[P_OUT]->load()));
    sMix.setCurrentAndTargetValue (p[P_MIX]->load() * 0.01f);

    capIn.assign (kScopeMax, 0.0f); capOut.assign (kScopeMax, 0.0f);
    capturing = false; capPos = capWait = 0;

    stHp.set (180.0f, (float) sr); stHp.reset();
    const float apF[6] = { 260.0f, 610.0f, 1350.0f, 2900.0f, 5900.0f, 11000.0f };
    for (int i = 0; i < 6; ++i) { stAp[i].setAllpass (apF[i], (float) sr, 0.6f); stAp[i].reset(); }

    curOS = curFilter = -1;
    configure ((int) p[P_OS]->load(), (int) p[P_OSF]->load());
}

void UnPeuProcessor::configure (int osIndex, int filterIndex)
{
    curOS = juce::jlimit (0, 3, osIndex);
    curFilter = juce::jlimit (0, 1, filterIndex);
    osFactor = 1 << curOS;
    activeOS = curOS == 0 ? nullptr : oversamplers[curFilter][curOS].get();
    if (activeOS != nullptr) activeOS->reset();

    lookOS = lookBase * osFactor;
    const float fs = (float) (sr * osFactor);
    for (auto& c : ch)
    {
        c.split.reset(); c.resid.reset(); c.pre.reset(); c.post.reset();
        c.dl.reset(); c.dh.reset(); c.draw.reset();
        c.hmax.reset(); c.hmax.setWindow (lookOS + 1);
        c.env = c.fastEnv = c.slowEnv = c.prevN = c.dirS = 0; c.dcX = c.dcY = 0;
    }
    fastA = std::exp (-1.0f / (0.0002f * fs)); fastR = std::exp (-1.0f / (0.005f * fs));
    slowA = std::exp (-1.0f / (0.012f * fs));  slowR = std::exp (-1.0f / (0.12f * fs));
    dirCoef = 1.0f - std::exp (-1.0f / (0.0004f * fs));
    lastFreq = -1; lastEmph = 1000;
    updateFilters();

    const float osLat = activeOS != nullptr ? activeOS->getLatencyInSamples() : 0.0f;
    const float lat = osLat + (float) lookBase;
    latencyExact = lat;
    dryDelay.reset();
    dryDelay.setDelay (lat);
    setLatencySamples (juce::roundToInt (lat));
}

void UnPeuProcessor::updateFilters()
{
    const float fs = (float) (sr * osFactor);
    const float f = p[P_DFREQ]->load(), e = p[P_EMPH]->load();
    if (f != lastFreq)
    {
        for (auto& c : ch) { c.split.set (f, fs); c.resid.set (f, fs); }
        lastFreq = f;
    }
    if (e != lastEmph)
    {
        for (auto& c : ch) { c.pre.setHighShelf (2500.0f, fs, e, false); c.post.setHighShelf (2500.0f, fs, e, true); }
        lastEmph = e;
    }
    relCoef = std::exp (-1.0f / (p[P_DSPEED]->load() * 0.001f * fs));
}

void UnPeuProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0) return;

    if ((int) p[P_OS]->load() != curOS || (int) p[P_OSF]->load() != curFilter)
        configure ((int) p[P_OS]->load(), (int) p[P_OSF]->load());
    updateFilters();

    const float gainDb = p[P_GAIN]->load();
    sGain.setTargetValue (juce::Decibels::decibelsToGain (gainDb));
    sDetail.setTargetValue (p[P_DETAIL]->load() * 0.01f);
    sKnee.setTargetValue (p[P_KNEE]->load() * 0.01f);
    sCeil.setTargetValue (juce::Decibels::decibelsToGain (p[P_CEIL]->load()));
    const bool match = p[P_MATCH]->load() > 0.5f;
    sOut.setTargetValue (juce::Decibels::decibelsToGain (p[P_OUT]->load() - (match ? gainDb : 0.0f)));
    sMix.setTargetValue (p[P_MIX]->load() * 0.01f);

    const int algo = juce::jlimit (0, NUM_ALGOS - 1, (int) p[P_ALGO]->load());
    const int dmode = (int) p[P_DMODE]->load();
    const bool delta = p[P_DELTA]->load() > 0.5f;
    const int safety = (int) p[P_SAFE]->load();
    const bool dcOn = p[P_DC]->load() > 0.5f;
    const float punch = p[P_PUNCH]->load() * 0.01f;
    const float bias = p[P_ASYM]->load() * 0.01f * 0.3f;
    const bool emphOn = std::abs (p[P_EMPH]->load()) > 0.01f;
    const float link = numCh == 2 ? p[P_LINK]->load() * 0.01f : 0.0f;
    const float steal = p[P_STEAL]->load() * 0.01f;
    const bool useSplit = dmode != 1, useResid = dmode != 0;
    const float slewScale = (float) (sr * osFactor / 48000.0) / 0.35f;   // slew per 48k-sample, 0.35 = full
    const float dcR = 1.0f - (float) (2.0 * juce::MathConstants<double>::pi * 3.0 / (sr * osFactor));
    const float biasOut = shape (algo, bias, 0.5f);
    const float stereo = numCh == 2 && ! delta ? p[P_STEREO]->load() * 0.01f : 0.0f;

    {
        const int want = juce::jlimit (16, kScopeMax, juce::roundToInt (p[P_STIME]->load() * 0.001 * sr));
        if (! capturing) capLen = want;
    }

    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += maxBlock)
    {
        const int len = juce::jmin (maxBlock, total - start);

        for (int c = 0; c < numCh; ++c)
        {
            const float* x = buffer.getReadPointer (c, start);
            float* dd = dryBuf.getWritePointer (c);
            for (int i = 0; i < len; ++i) { dryDelay.pushSample (c, x[i]); dd[i] = dryDelay.popSample (c); }
        }
        for (int i = 0; i < len; ++i)
        {
            vGain[(size_t) i] = sGain.getNextValue(); vDetail[(size_t) i] = sDetail.getNextValue();
            vKnee[(size_t) i] = sKnee.getNextValue(); vCeil[(size_t) i] = sCeil.getNextValue();
        }

        auto full = juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, (size_t) numCh).getSubBlock ((size_t) start, (size_t) len);
        auto osb = activeOS != nullptr ? activeOS->processSamplesUp (full) : full;
        const int osLen = (int) osb.getNumSamples();
        float* d[2] = { osb.getChannelPointer (0), numCh > 1 ? osb.getChannelPointer (1) : nullptr };

        for (int i = 0; i < osLen; ++i)
        {
            const size_t bi = (size_t) (i / osFactor);
            const float G = vGain[bi], k = vDetail[bi], knee = vKnee[bi], ceil = vCeil[bi];

            float Ld[2], Hd[2], ud[2], rawd[2], kn[2], slew[2], env[2], dir[2] = { 0, 0 };
            for (int c = 0; c < numCh; ++c)
            {
                auto& s = ch[c];
                const float u = d[c][i] * G;
                s.draw.push (u);
                const float v = (emphOn ? s.pre.tick (u) : u) + bias * ceil;
                float L, hp; s.split.tick (v, L, hp);
                const float H = v - L;                       // complementary: L + H == v exactly
                s.dl.push (L); s.dh.push (H);
                s.env = std::max (s.hmax.push (std::abs (H)), s.env * relCoef);

                const float a = std::abs (v);
                s.fastEnv = a + (a > s.fastEnv ? fastA : fastR) * (s.fastEnv - a);
                s.slowEnv = a + (a > s.slowEnv ? slowA : slowR) * (s.slowEnv - a);
                const float tr = juce::jlimit (0.0f, 1.0f, (s.fastEnv / (s.slowEnv + 1.0e-6f) - 1.0f) / 1.5f);
                kn[c] = punch >= 0 ? knee * (1.0f - punch * tr) : knee + (-punch) * tr * (1.0f - knee);

                Ld[c] = s.dl.ago (lookOS); Hd[c] = s.dh.ago (lookOS); ud[c] = Ld[c] + Hd[c];
                rawd[c] = s.draw.ago (lookOS);
                const float n = ud[c] / ceil;
                slew[c] = juce::jlimit (0.0f, 1.0f, std::abs (n - s.prevN) * slewScale);
                s.dirS += dirCoef * ((std::abs (n) >= std::abs (s.prevN) ? 1.0f : -1.0f) - s.dirS);
                dir[c] = s.dirS;
                s.prevN = n;
                env[c] = s.env;
            }
            if (numCh == 2)
            {
                const float m = std::max (env[0], env[1]);
                env[0] += link * (m - env[0]); env[1] += link * (m - env[1]);
            }

            // stereo-linkable clip of v[] against ceilings c[]
            auto clipPair = [&] (const float* v, const float* cl, float* y)
            {
                for (int c = 0; c < numCh; ++c) y[c] = cl[c] * shape (algo, v[c] / cl[c], kn[c], slew[c], dir[c]);
                if (link > 0.0f)
                {
                    const float n0 = std::abs (v[0] / cl[0]), n1 = std::abs (v[1] / cl[1]);
                    const float m = std::max (n0, n1);
                    if (m > 1.0e-9f)
                    {
                        const float g = shape (algo, m, 0.5f * (kn[0] + kn[1]), std::max (slew[0], slew[1]), 0.5f * (dir[0] + dir[1])) / m;
                        for (int c = 0; c < 2; ++c) y[c] += link * (v[c] * g - y[c]);
                    }
                }
            };

            float cf[2], base[2], cls[2] = { ceil, ceil };
            clipPair (ud, cls, cf);

            if (useSplit && k > 0.0f)
            {
                float cL[2], ls[2];
                for (int c = 0; c < numCh; ++c) cL[c] = std::max (ceil * (1.0f - steal), ceil - env[c]);
                clipPair (Ld, cL, ls);
                for (int c = 0; c < numCh; ++c) base[c] = cf[c] + k * (ls[c] + Hd[c] - cf[c]);
            }
            else
                for (int c = 0; c < numCh; ++c) base[c] = cf[c];

            for (int c = 0; c < numCh; ++c)
            {
                auto& s = ch[c];
                float y = base[c] - biasOut * ceil;
                if (useResid && k > 0.0f)
                {
                    float lp, hp; s.resid.tick (ud[c] - base[c], lp, hp);   // detail flattened by the clipper
                    const float inj = k * hp;
                    const float room = std::max (0.0f, inj > 0 ? ceil - y : ceil + y);
                    if (room > 1.0e-6f) y += room * std::tanh (inj / room);
                }
                if (emphOn) y = s.post.tick (y);
                if (dcOn) { const float o = y - s.dcX + dcR * s.dcY; s.dcX = y; s.dcY = o; y = o; }
                if (safety >= 1) y = juce::jlimit (-ceil, ceil, y);
                d[c][i] = delta ? rawd[c] - y : y;
            }
        }

        if (activeOS != nullptr) activeOS->processSamplesDown (full);

        // base-rate post: DC, true-peak safety, mix, scope, out
        float* w[2] = { buffer.getWritePointer (0, start), numCh > 1 ? buffer.getWritePointer (1, start) : nullptr };
        const float* dr[2] = { dryBuf.getReadPointer (0), numCh > 1 ? dryBuf.getReadPointer (1) : nullptr };
        float pk = outPeak.load();
        for (int i = 0; i < len; ++i)
        {
            const float G = vGain[(size_t) i], ceil = vCeil[(size_t) i];
            const float mix = sMix.getNextValue(), og = sOut.getNextValue();
            float y[2] = { 0, 0 }, dry[2] = { 0, 0 };
            for (int c = 0; c < numCh; ++c)
            {
                y[c] = w[c][i];
                dry[c] = dr[c][i] * G;
                if (! delta) y[c] = dry[c] + mix * (y[c] - dry[c]);
            }

            // STEREOIZE: side += decorrelated (allpassed, bass-free) mid. L+R = 2*mid exactly -> mono sum untouched.
            {
                const float M = 0.5f * (y[0] + y[1]);
                float lp, hp; stHp.tick (M, lp, hp);
                float dcor = hp;
                for (auto& a : stAp) dcor = a.tick (dcor);
                if (stereo > 0.0f) { const float add = stereo * 0.9f * dcor; y[0] += add; y[1] -= add; }
            }

            if (! delta && safety == 2)
            {
                if (stereo > 0.0f)
                {   // linked guard: same gain on both sides keeps the mono sum free of any cancellation
                    const float m = std::max (std::abs (y[0]), std::abs (y[1]));
                    if (m > ceil) { const float gg = ceil / m; y[0] *= gg; y[1] *= gg; }
                }
                else
                    for (int c = 0; c < numCh; ++c) y[c] = juce::jlimit (-ceil, ceil, y[c]);
            }

            float inN = 0, outN = 0;
            for (int c = 0; c < numCh; ++c)
            {
                if (c == 0) { inN = dry[0] / ceil; outN = y[0] / ceil; }
                else        { inN = 0.5f * (inN + dry[1] / ceil); outN = 0.5f * (outN + y[1] / ceil); }
                const float o = y[c] * og;
                w[c][i] = o;
                pk = std::max (pk, std::abs (o));
            }

            // triggered frame capture: the scope never scrolls, it redraws a whole frame in place
            if (! capturing)
            {
                ++capWait;
                if ((capPrev < 0.0f && inN >= 0.0f) || capWait > capLen) { capturing = true; capPos = 0; capWait = 0; capPeakIn = capPeakOut = 0; }
            }
            capPrev = inN;
            if (capturing)
            {
                capIn[(size_t) capPos] = inN; capOut[(size_t) capPos] = outN;
                capPeakIn = std::max (capPeakIn, std::abs (inN)); capPeakOut = std::max (capPeakOut, std::abs (outN));
                if (++capPos >= capLen)
                {
                    capturing = false;
                    const juce::SpinLock::ScopedTryLockType lock (scopeLock);
                    if (lock.isLocked())
                    {
                        std::copy (capIn.begin(), capIn.begin() + capLen, published.in.begin());
                        std::copy (capOut.begin(), capOut.begin() + capLen, published.out.begin());
                        published.length = capLen; published.ceilLin = ceil; ++published.serial;
                    }
                    clipDb.store (capPeakOut > 1.0e-6f ? juce::jmax (0.0f, juce::Decibels::gainToDecibels (capPeakIn / capPeakOut)) : 0.0f);
                }
            }
        }
        outPeak.store (pk);
    }
}

bool UnPeuProcessor::fetchScope (ScopeFrame& dst)
{
    const juce::SpinLock::ScopedLockType lock (scopeLock);
    if (published.serial == dst.serial || published.length == 0) return false;
    if (dst.in.size() < (size_t) kScopeMax) { dst.in.resize (kScopeMax); dst.out.resize (kScopeMax); }
    std::copy (published.in.begin(), published.in.begin() + published.length, dst.in.begin());
    std::copy (published.out.begin(), published.out.begin() + published.length, dst.out.begin());
    dst.length = published.length; dst.ceilLin = published.ceilLin; dst.serial = published.serial;
    return true;
}

void UnPeuProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void UnPeuProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* UnPeuProcessor::createEditor() { return new UnPeuEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UnPeuProcessor(); }
