#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"

class UnPeuProcessor : public juce::AudioProcessor
{
public:
    UnPeuProcessor();
    ~UnPeuProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "UN PEU"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- scope (frozen frames, triggered) ----
    static constexpr int kScopeMax = 48000;   // samples at base rate (after decimation to <= 240 kHz/ ...)
    struct ScopeFrame { std::vector<float> in, out; int length = 0; float ceilLin = 1.0f; uint32_t serial = 0; };
    bool fetchScope (ScopeFrame& dst);              // UI thread
    std::atomic<float> clipDb { 0.0f };             // peak reduction of last frame
    std::atomic<float> outPeak { 0.0f };
    float latencyExact = 0.0f;

private:
    void configure (int osIndex, int filterIndex);
    void updateFilters();

    std::unique_ptr<juce::dsp::Oversampling<float>> oversamplers[2][4];
    juce::dsp::Oversampling<float>* activeOS = nullptr;
    int curOS = -1, curFilter = -1, osFactor = 1;
    double sr = 48000.0; int maxBlock = 512;

    // per channel state (stereo max)
    struct Chan
    {
        unpeu::SVF split, resid;
        unpeu::Biquad pre, post;
        unpeu::Ring dl, dh, draw;
        unpeu::RunningMax hmax;
        float env = 0, fastEnv = 0, slowEnv = 0, prevN = 0, dirS = 0;
        float dcX = 0, dcY = 0;
    } ch[2];

    // stereoize: decorrelated copy of the mid, added to the side only (L+R untouched)
    unpeu::SVF stHp; unpeu::Biquad stAp[6]; float stLastSr = 0;

    int lookBase = 24, lookOS = 24;
    float relCoef = 0.99f, dirCoef = 0.01f, fastA = 0, fastR = 0, slowA = 0, slowR = 0;
    float lastFreq = -1, lastEmph = 1000;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> dryDelay { 1 << 16 };
    juce::SmoothedValue<float> sGain, sDetail, sKnee, sCeil, sOut, sMix;
    std::vector<float> vGain, vDetail, vKnee, vCeil;
    juce::AudioBuffer<float> dryBuf;

    // scope capture
    std::vector<float> capIn, capOut; int capLen = 0, capPos = 0, capWait = 0; bool capturing = false; float capPrev = 0;
    float capPeakIn = 0, capPeakOut = 0;
    ScopeFrame published; juce::SpinLock scopeLock;

    std::atomic<float>* p[32] {};
    enum { P_GAIN, P_DETAIL, P_KNEE, P_OUT, P_ALGO, P_OS, P_DELTA, P_CEIL, P_MIX, P_PUNCH, P_ASYM, P_EMPH, P_LINK,
           P_DMODE, P_DFREQ, P_DSPEED, P_STEAL, P_OSF, P_SAFE, P_DC, P_MATCH, P_STIME, P_STEREO, P_COUNT };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UnPeuProcessor)
};
