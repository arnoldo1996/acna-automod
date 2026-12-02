#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

#include "Core/Constants.h"

namespace acna::automod
{

//==============================================================================
enum GlobalParam
{
    gAmount = 0, gRate, gSmooth, gSeed, gInput, gOutput, gBypass,
    gTempoSync, gBpm, gGenPreset, gTrigGenerate, gTrigRandomise,
    gTrigMutate, gTrigPrism, gTrigRoute,
    kNumGlobalParams
};

enum SlotParam
{
    spEnabled = 0, spGain,
    kNumSlotParams
};

enum LaneParam
{
    lpEnabled = 0, lpGen, lpRate, lpDepth, lpBase, lpPhase,
    lpPolarity, lpSmooth, lpSeed, lpSlot, lpParam,
    kNumLaneParams
};

//==============================================================================
/** A tiny cached parameter surface. Atomic pointers are read on the audio
    thread; the values themselves are written by the host/APVTS. */
struct ParamHandles
{
    std::array<std::atomic<float>*, kNumGlobalParams> g{};

    struct Slot
    {
        std::array<std::atomic<float>*, kNumSlotParams> p{};
    };
    std::array<Slot, kNumSlots> slot{};

    struct Lane
    {
        std::array<std::atomic<float>*, kNumLaneParams> p{};

        std::atomic<float>* enabled()  const noexcept { return p[lpEnabled]; }
        std::atomic<float>* gen()      const noexcept { return p[lpGen]; }
        std::atomic<float>* rate()     const noexcept { return p[lpRate]; }
        std::atomic<float>* depth()    const noexcept { return p[lpDepth]; }
        std::atomic<float>* base()     const noexcept { return p[lpBase]; }
        std::atomic<float>* phase()    const noexcept { return p[lpPhase]; }
        std::atomic<float>* polarity() const noexcept { return p[lpPolarity]; }
        std::atomic<float>* smooth()   const noexcept { return p[lpSmooth]; }
        std::atomic<float>* seed()     const noexcept { return p[lpSeed]; }
        std::atomic<float>* destSlot() const noexcept { return p[lpSlot]; }
        std::atomic<float>* destParam()const noexcept { return p[lpParam]; }
    };
    std::array<Lane, kNumLanes> lane{};

    void build (juce::AudioProcessorValueTreeState& apvts);
};

//==============================================================================
/** Actions that must run on the message thread (they can allocate or touch
    hosted plug-ins). processBlock only publishes the request. */
enum class PendingAction
{
    None = 0, Generate, Randomise, Mutate, Prism, Route
};

/** Small lock-free window that the audio thread publishes for the UI. */
struct Shared
{
    std::array<std::atomic<float>, kNumLanes> lanePhase {};
    std::array<std::atomic<float>, kNumLanes> laneValue {};
    std::atomic<int>   selectedLane { 0 };
    std::atomic<int>   selectedSlot { 0 };
    std::atomic<float> peakL { 0.0f };
    std::atomic<float> peakR { 0.0f };
    std::atomic<int>   loadedSlots { 0 };
    std::atomic<bool>  scanning { false };
    std::atomic<float> scanProgress { 0.0f };

    void reset() noexcept;
};

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

} // namespace acna::automod
