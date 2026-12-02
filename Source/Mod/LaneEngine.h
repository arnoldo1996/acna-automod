#pragma once

#include <array>
#include "Core/Constants.h"

namespace acna::automod
{

//==============================================================================
/** Everything the audio thread needs for one lane in one block. */
struct LaneSnapshot
{
    bool        enabled = false;
    GenType     type = GenType::Chaos;
    int         seed = 0;
    int         division = 2;
    float       phaseOffset = 0.0f;
    Polarity    polarity = Polarity::Unipolar;
    float       smoothMs = 20.0f;
    int         destSlot = 0;
    int         destParam = 0;
    const float* lut = nullptr;
};

struct LaneOutput
{
    std::array<float, kNumLanes> value {};   // smoothed 0..1, before polarity
    std::array<float, kNumLanes> phase {};   // 0..1, for the UI playhead
};

//==============================================================================
/** Advances the eight lane phases and samples the LUTs once per block.

    This runs at control rate (one value per lane per block), which is exactly
    the rate at which a hosted VST3 can accept parameter changes. It costs eight
    LUT reads and eight one-pole updates per block.
*/
class LaneEngine
{
public:
    LaneEngine() = default;

    void prepare (double sampleRate);
    void reset();

    /** ppq is the host's quarter-note position. When transportValid && playing
        is false the lanes free-run from the last phase at the supplied bpm. */
    void renderBlock (const LaneSnapshot* lanes, int numLanes,
                      double ppq, bool transportValid, bool playing,
                      double bpm, int numSamples,
                      float globalRate, float globalSmoothMs) noexcept;

    const LaneOutput& output() const noexcept { return out; }

private:
    double sr = 48000.0;
    std::array<double, kNumLanes> freePhase {};   // cycles
    std::array<float, kNumLanes>  smoothed {};
    LaneOutput out;

    JUCE_DECLARE_NON_COPYABLE (LaneEngine)
};

} // namespace acna::automod
