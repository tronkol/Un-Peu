#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ClipDSP.h"

namespace ID
{
    // main
    inline const juce::String gain = "gain", detail = "detail", knee = "knee", out = "out";
    inline const juce::String algo = "algo", os = "os", delta = "delta";
    // advanced
    inline const juce::String ceiling = "ceiling", mix = "mix", punch = "punch", asym = "asym", emph = "emph", link = "link", stereo = "stereo";
    inline const juce::String dmode = "dmode", dfreq = "dfreq", dspeed = "dspeed", steal = "steal";
    inline const juce::String osfilter = "osfilter", safety = "safety", dc = "dc", match = "match";
    inline const juce::String stime = "stime", srange = "srange", hold = "hold", curve = "curve", skin = "skin";
}

namespace params
{
inline juce::String fmt (float v, int dec, const juce::String& unit)
{
    return juce::String (v, dec) + (unit.isEmpty() ? "" : " " + unit);
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto fl = [&] (const String& id, const String& name, NormalisableRange<float> r, float def,
                   std::function<String (float)> toText)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([toText] (float v, int) { return toText (v); })));
    };
    auto db  = [] (float v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
    auto pc  = [] (float v) { return String (juce::roundToInt (v)) + " %"; };
    auto bip = [] (float v) { return (v > 0 ? "+" : "") + String (juce::roundToInt (v)) + " %"; };

    fl (ID::gain,   "Gain",   { 0.0f, 24.0f, 0.01f }, 0.0f, db);
    fl (ID::detail, "Detail", { 0.0f, 100.0f, 0.1f }, 60.0f, pc);
    fl (ID::knee,   "Knee",   { 0.0f, 100.0f, 0.1f }, 30.0f, pc);
    fl (ID::out,    "Out",    { -24.0f, 12.0f, 0.01f }, 0.0f, db);

    StringArray algos; for (int i = 0; i < unpeu::NUM_ALGOS; ++i) algos.add (unpeu::algoNames()[i]);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::algo, 1 }, "Algorithm", algos, unpeu::TANH));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::os, 1 }, "Oversampling", StringArray { "1x", "2x", "4x", "8x" }, 2));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ID::delta, 1 }, "Delta", false));

    fl (ID::ceiling, "Ceiling",  { -12.0f, 0.0f, 0.01f }, 0.0f, [] (float v) { return String (v, 1) + " dB"; });
    fl (ID::mix,     "Mix",      { 0.0f, 100.0f, 0.1f }, 100.0f, pc);
    fl (ID::punch,   "Punch",    { -100.0f, 100.0f, 0.1f }, 0.0f, bip);
    fl (ID::asym,    "Asym",     { 0.0f, 100.0f, 0.1f }, 0.0f, pc);
    fl (ID::emph,    "Emphasis", { -9.0f, 9.0f, 0.01f }, 0.0f, db);
    fl (ID::link,    "Link",     { 0.0f, 100.0f, 0.1f }, 100.0f, pc);
    fl (ID::stereo,  "Stereoize", { 0.0f, 100.0f, 0.1f }, 0.0f, pc);

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::dmode, 1 }, "Detail Mode", StringArray { "SPLIT", "RESIDUE", "HYBRID" }, 0));
    fl (ID::dfreq,  "Detail Freq",  NormalisableRange<float> (200.0f, 12000.0f, 1.0f, 0.3f), 1800.0f,
        [] (float v) { return v >= 1000 ? String (v / 1000.0f, 1) + " kHz" : String (juce::roundToInt (v)) + " Hz"; });
    fl (ID::dspeed, "Detail Speed", NormalisableRange<float> (1.0f, 120.0f, 0.1f, 0.45f), 12.0f, [] (float v) { return String (v, v < 10 ? 1 : 0) + " ms"; });
    fl (ID::steal,  "Steal",        { 5.0f, 90.0f, 0.1f }, 45.0f, pc);

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::osfilter, 1 }, "OS Filter", StringArray { "LINEAR", "MINIMUM" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::safety, 1 }, "Safety", StringArray { "OFF", "OS", "TRUE" }, 2));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ID::dc, 1 }, "DC Block", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ID::match, 1 }, "Gain Match", false));

    fl (ID::stime,  "Scope Time",  NormalisableRange<float> (5.0f, 200.0f, 0.1f, 0.5f), 40.0f, [] (float v) { return String (juce::roundToInt (v)) + " ms"; });
    fl (ID::srange, "Scope Range", { 1.0f, 6.0f, 0.01f }, 2.0f, [] (float v) { return "x" + String (v, 1); });
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ID::hold, 1 }, "Hold", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ID::curve, 1 }, "Curve", true));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ID::skin, 1 }, "Skin", StringArray { "NERO", "SENAPE", "GRIGIO" }, 0));

    return { p.begin(), p.end() };
}
} // namespace params
