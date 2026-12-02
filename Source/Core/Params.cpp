#include "Core/Params.h"
#include "Core/ParamIDs.h"

namespace acna::automod
{

//==============================================================================
float beatsPerCycle (int division) noexcept
{
    // 1/4, 1/8, 1/16, 1/32, 1/4., 1/8., 1/16., 1/4T, 1/8T, 1/16T,
    // 1/2, 1/1, 2 Bar, 4 Bar, 8 Bar, 16 Bar
    static constexpr float beats[] = {
        1.0f, 0.5f, 0.25f, 0.125f,
        1.5f, 0.75f, 0.375f,
        2.0f / 3.0f, 1.0f / 3.0f, 1.0f / 6.0f,
        2.0f, 4.0f,
        8.0f, 16.0f, 32.0f, 64.0f
    };

    const int i = juce::jlimit (0, (int) (sizeof (beats) / sizeof (beats[0])) - 1, division);
    return beats[i];
}

//==============================================================================
namespace
{
    juce::StringArray namesFrom (const char* csv)
    {
        auto parts = juce::StringArray::fromTokens (juce::String (csv), ",", "");
        for (auto& p : parts)
            p = p.trim();
        return parts;
    }

    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
    using FloatAttributes  = juce::AudioParameterFloatAttributes;
    using ChoiceAttributes = juce::AudioParameterChoiceAttributes;
    using IntAttributes    = juce::AudioParameterIntAttributes;
    using BoolAttributes   = juce::AudioParameterBoolAttributes;

    juce::ParameterID pid (const char* id) { return juce::ParameterID { id, 1 }; }
}

//==============================================================================
Layout createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.reserve (kNumGlobalParams + kNumSlots * kNumSlotParams + kNumLanes * kNumLaneParams);

    auto addFloat = [&] (const char* id, const char* name, juce::NormalisableRange<float> range,
                         float def, const char* label)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (id), name, range, def, FloatAttributes().withLabel (label)));
    };

    auto addInt = [&] (const char* id, const char* name, int min, int max, int def, const char* label)
    {
        params.push_back (std::make_unique<juce::AudioParameterInt> (
            pid (id), name, min, max, def, IntAttributes().withLabel (label)));
    };

    auto addBool = [&] (const char* id, const char* name, bool def, const char* label = "")
    {
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            pid (id), name, def, BoolAttributes().withLabel (label)));
    };

    auto addChoice = [&] (const char* id, const char* name, const char* csv, int def)
    {
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            pid (id), name, namesFrom (csv), def, ChoiceAttributes()));
    };

    // ---- global -----------------------------------------------------------
    addFloat (param::gAmount, "Amount",        { 0.0f, 100.0f, 0.01f }, 50.0f, "%");
    {
        juce::NormalisableRange<float> r { 0.25f, 4.0f, 0.001f };
        r.setSkewForCentre (1.0f);
        addFloat (param::gRate, "Global Rate", r, 1.0f, "x");
    }
    addFloat (param::gSmooth, "Global Smooth", { 0.0f, 250.0f, 0.1f }, 20.0f, "ms");
    addInt   (param::gSeed,   "Seed",          0, 9999, 1, "");
    addFloat (param::gInput,  "Input",         { -24.0f, 24.0f, 0.01f }, 0.0f, "dB");
    addFloat (param::gOutput, "Output",        { -24.0f, 24.0f, 0.01f }, 0.0f, "dB");
    addBool  (param::gBypass,    "Bypass", false);
    addBool  (param::gTempoSync, "Tempo Sync", true);
    addFloat (param::gBpm,    "BPM",           { 20.0f, 300.0f, 0.1f }, 120.0f, "BPM");
    addChoice(param::gGenPreset, "Generator",  "Chaos,Neuro,Reflector,S & H", 0);
    addBool  (param::gTrigGenerate,  "Generate",   false);
    addBool  (param::gTrigRandomise, "Randomise",  false);
    addBool  (param::gTrigMutate,    "Mutate",     false);
    addBool  (param::gTrigPrism,     "Prism",      false);
    addBool  (param::gTrigRoute,     "Scatter",    false);

    // ---- chain slots ------------------------------------------------------
    for (int s = 0; s < kNumSlots; ++s)
    {
        addBool  (param::slotId (param::sEnabled, s).toRawUTF8(), ("Slot " + juce::String (s + 1) + " On").toRawUTF8(), true);
        addFloat (param::slotId (param::sGain, s).toRawUTF8(), ("Slot " + juce::String (s + 1) + " Gain").toRawUTF8(),
                  { -24.0f, 24.0f, 0.01f }, 0.0f, "dB");
    }

    // ---- modulation lanes -------------------------------------------------
    for (int l = 0; l < kNumLanes; ++l)
    {
        const auto n = juce::String (l + 1);
        const auto name = [&n] (const char* base) { return juce::String (base) + " " + n; };

        addBool  (param::laneId (param::lEnabled,  l).toRawUTF8(), name ("Lane On").toRawUTF8(), l < 2);
        addChoice(param::laneId (param::lGen,      l).toRawUTF8(), name ("Generator").toRawUTF8(), kGeneratorNames, 0);
        addChoice(param::laneId (param::lRate,     l).toRawUTF8(), name ("Rate").toRawUTF8(), kDivisionNames, 2);
        addFloat (param::laneId (param::lDepth,    l).toRawUTF8(), name ("Depth").toRawUTF8(), { -100.0f, 100.0f, 0.01f }, 40.0f, "%");
        addFloat (param::laneId (param::lBase,     l).toRawUTF8(), name ("Base").toRawUTF8(), { 0.0f, 1.0f, 0.0001f }, 0.5f, "");
        addFloat (param::laneId (param::lPhase,    l).toRawUTF8(), name ("Phase").toRawUTF8(), { 0.0f, 1.0f, 0.0001f }, 0.0f, "");
        addChoice(param::laneId (param::lPolarity, l).toRawUTF8(), name ("Polarity").toRawUTF8(), kPolarityNames, 0);
        addFloat (param::laneId (param::lSmooth,   l).toRawUTF8(), name ("Smooth").toRawUTF8(), { 0.0f, 250.0f, 0.1f }, 20.0f, "ms");
        addInt   (param::laneId (param::lSeed,     l).toRawUTF8(), name ("Seed").toRawUTF8(), 0, 9999, 137 * l + 11, "");
        addInt   (param::laneId (param::lSlot,     l).toRawUTF8(), name ("Dest Slot").toRawUTF8(), 0, kNumSlots - 1, 0, "");
        addInt   (param::laneId (param::lParam,    l).toRawUTF8(), name ("Dest Param").toRawUTF8(), -1, kMaxParams - 1, -1, "");
    }

    return { params.begin(), params.end() };
}

//==============================================================================
void ParamHandles::build (juce::AudioProcessorValueTreeState& apvts)
{
    auto grab = [&apvts] (const juce::String& id) { return apvts.getRawParameterValue (id); };

    g[gAmount]        = grab (param::gAmount);
    g[gRate]          = grab (param::gRate);
    g[gSmooth]        = grab (param::gSmooth);
    g[gSeed]          = grab (param::gSeed);
    g[gInput]         = grab (param::gInput);
    g[gOutput]        = grab (param::gOutput);
    g[gBypass]        = grab (param::gBypass);
    g[gTempoSync]     = grab (param::gTempoSync);
    g[gBpm]           = grab (param::gBpm);
    g[gGenPreset]     = grab (param::gGenPreset);
    g[gTrigGenerate]  = grab (param::gTrigGenerate);
    g[gTrigRandomise] = grab (param::gTrigRandomise);
    g[gTrigMutate]    = grab (param::gTrigMutate);
    g[gTrigPrism]     = grab (param::gTrigPrism);
    g[gTrigRoute]     = grab (param::gTrigRoute);

    for (int s = 0; s < kNumSlots; ++s)
    {
        slot[(size_t) s].p[spEnabled] = grab (param::slotId (param::sEnabled, s));
        slot[(size_t) s].p[spGain]    = grab (param::slotId (param::sGain, s));
    }

    for (int l = 0; l < kNumLanes; ++l)
    {
        auto& L = lane[(size_t) l];
        L.p[lpEnabled]  = grab (param::laneId (param::lEnabled, l));
        L.p[lpGen]      = grab (param::laneId (param::lGen, l));
        L.p[lpRate]     = grab (param::laneId (param::lRate, l));
        L.p[lpDepth]    = grab (param::laneId (param::lDepth, l));
        L.p[lpBase]     = grab (param::laneId (param::lBase, l));
        L.p[lpPhase]    = grab (param::laneId (param::lPhase, l));
        L.p[lpPolarity] = grab (param::laneId (param::lPolarity, l));
        L.p[lpSmooth]   = grab (param::laneId (param::lSmooth, l));
        L.p[lpSeed]     = grab (param::laneId (param::lSeed, l));
        L.p[lpSlot]     = grab (param::laneId (param::lSlot, l));
        L.p[lpParam]    = grab (param::laneId (param::lParam, l));
    }
}

//==============================================================================
void Shared::reset() noexcept
{
    for (int l = 0; l < kNumLanes; ++l)
    {
        lanePhase[(size_t) l].store (0.0f);
        laneValue[(size_t) l].store (0.0f);
    }
    selectedLane.store (0);
    selectedSlot.store (0);
    peakL.store (0.0f);
    peakR.store (0.0f);
    loadedSlots.store (0);
    scanning.store (false);
    scanProgress.store (0.0f);
}

} // namespace acna::automod
