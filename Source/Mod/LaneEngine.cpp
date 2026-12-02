#include "Mod/LaneEngine.h"
#include "Mod/Generator.h"

namespace acna::automod
{

void LaneEngine::prepare (double sampleRate)
{
    sr = juce::jmax (8000.0, sampleRate);
    reset();
}

void LaneEngine::reset()
{
    for (int l = 0; l < kNumLanes; ++l)
    {
        freePhase[(size_t) l] = 0.0;
        smoothed[(size_t) l] = 0.5f;
        out.value[(size_t) l] = 0.5f;
        out.phase[(size_t) l] = 0.0f;
    }
}

void LaneEngine::renderBlock (const LaneSnapshot* lanes, int numLanes,
                              double ppq, bool transportValid, bool playing,
                              double bpm, int numSamples,
                              float globalRate, float globalSmoothMs) noexcept
{
    const double safeSr  = juce::jmax (8000.0, sr);
    const double safeBpm = juce::jlimit (20.0, 300.0, bpm);
    const double rate    = juce::jlimit (0.25f, 4.0f, globalRate);
    const double dt      = (double) juce::jmax (1, numSamples) / safeSr;

    for (int l = 0; l < juce::jmin (numLanes, kNumLanes); ++l)
    {
        const auto& s = lanes[(size_t) l];

        if (! s.enabled || s.lut == nullptr)
        {
            out.value[(size_t) l] = smoothed[(size_t) l];
            out.phase[(size_t) l] = (float) (freePhase[(size_t) l] - std::floor (freePhase[(size_t) l]));
            continue;
        }

        const double beats = juce::jmax (0.0001, (double) beatsPerCycle (s.division) / rate);
        double phase = 0.0;

        if (transportValid && playing)
        {
            phase = ppq / beats + (double) s.phaseOffset;
            // Keep the free-run accumulator in sync so a transport stop does not jump.
            freePhase[(size_t) l] = phase;
        }
        else
        {
            freePhase[(size_t) l] += (safeBpm / 60.0) * dt / beats;
            phase = freePhase[(size_t) l] + (double) s.phaseOffset;
        }

        phase -= std::floor (phase);
        const float raw = LutBank::sampleLut (s.lut, (float) phase);

        const float ms = juce::jmax (s.smoothMs, globalSmoothMs);
        float coeff = 1.0f;
        if (ms > 0.01f)
            coeff = (float) (1.0 - std::exp (-dt / ((double) ms * 0.001)));

        auto& sm = smoothed[(size_t) l];
        sm += coeff * (raw - sm);
        sm = clamp01 (sm);

        out.value[(size_t) l] = sm;
        out.phase[(size_t) l] = (float) phase;
    }
}

} // namespace acna::automod
