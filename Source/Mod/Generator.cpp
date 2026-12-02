#include "Mod/Generator.h"

namespace acna::automod
{

//==============================================================================
namespace
{
    inline juce::uint32 mix32 (juce::uint32 x) noexcept
    {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }

    /** Stable [0,1) hash for a seed/index pair. */
    inline float hash01 (int seed, int index) noexcept
    {
        const auto x = (juce::uint32) (seed * 0x9e3779b9 + index * 0x85ebca6b);
        return (float) ((mix32 (x) >> 8) & 0x00ffffffu) / 16777216.0f;
    }

    /** Periodic smooth value noise. The last lattice point interpolates back to
        the first, so a LUT wraps without a seam. */
    inline float periodicNoise (int seed, float u, int period) noexcept
    {
        period = juce::jmax (1, period);
        const float x  = u * (float) period;
        const int   i0 = (int) std::floor (x);
        const float f  = x - (float) i0;
        const int   a  = ((i0 % period) + period) % period;
        const int   b  = (a + 1) % period;
        const float va = hash01 (seed, a);
        const float vb = hash01 (seed, b);
        const float s  = f * f * (3.0f - 2.0f * f);
        return va + (vb - va) * s;
    }

    inline float smoothstep (float t) noexcept
    {
        return t * t * (3.0f - 2.0f * t);
    }

    float chaosAt (int seed, float u) noexcept
    {
        float value = 0.0f, amp = 1.0f, norm = 0.0f;
        int period = 4;

        for (int o = 0; o < 4; ++o)
        {
            value += amp * periodicNoise (seed + o * 17, u, period);
            norm  += amp;
            amp   *= 0.55f;
            period *= 2;
        }

        value /= norm;

        // A slow sine keeps the curve musical instead of purely noisy.
        const float phase = (float) (seed % 5) * 0.2f;
        const float bed = 0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * (u + phase));
        value = 0.82f * value + 0.18f * bed;

        return clamp01 (value);
    }

    float neuroAt (int seed, float u) noexcept
    {
        const int chunks = 10 + (seed % 9);
        const float pos = u * (float) chunks;
        const int c = juce::jlimit (0, chunks - 1, (int) std::floor (pos));
        const float t = pos - (float) c;

        const float a = hash01 (seed + 7, c);
        const float b = hash01 (seed + 13, c + 1);
        const int   kind = (int) (hash01 (seed + 31, c) * 6.0f) % 6;

        float v = a;

        switch (kind)
        {
            case 0: v = a + (b - a) * smoothstep (t); break;          // ramp
            case 1: v = a; break;                                     // hold
            case 2: v = (std::fmod (t * 4.0f, 1.0f) < 0.5f) ? a : b; break; // stutter
            case 3: v = a * std::pow (1.0f - t, 3.0f); break;         // drop
            case 4: v = std::floor (t * 4.0f) / 3.0f; break;          // staircase
            case 5: v = 0.5f + 0.5f * std::sin (juce::MathConstants<float>::pi
                                               * 2.0f * (a + (b - a) * t)); break;
            default: break;
        }

        // Hard transient at the head of each chunk.
        if (t < 0.045f)
            v = juce::jmax (v, b);

        // A little sub-chunk grit.
        v += (hash01 (seed + 41, c * 8 + (int) (t * 8.0f)) - 0.5f) * 0.12f;

        return clamp01 (v);
    }

    float sampleHoldAt (int seed, float u) noexcept
    {
        const int steps = 16 + (seed % 49);
        const int s = juce::jlimit (0, steps - 1, (int) (u * (float) steps));
        return hash01 (seed + 3, s);
    }

    float driftAt (int seed, float u) noexcept
    {
        static constexpr int periods[] = { 2, 3, 5, 8, 13, 21 };

        float value = 0.0f, amp = 1.0f, norm = 0.0f;
        for (int o = 0; o < 6; ++o)
        {
            value += amp * periodicNoise (seed + o * 23, u, periods[o]);
            norm  += amp;
            amp   *= 0.70f;
        }

        return clamp01 (value / norm);
    }

    float fractalAt (int seed, float u) noexcept
    {
        float value = 0.0f, norm = 0.0f;

        for (int k = 0; k < 8; ++k)
        {
            const int   f   = 1 + (int) (hash01 (seed + 5, k) * 7.0f);
            const float ph  = hash01 (seed + 9, k);
            const float amp = 1.0f / (float) f;
            value += amp * (0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi
                                                    * (f * u + ph)));
            norm  += amp;
        }

        return clamp01 (value / juce::jmax (0.0001f, norm));
    }
}

//==============================================================================
void renderGenerator (float* out, int numSamples, GenType type, int seed, int lane) noexcept
{
    if (out == nullptr || numSamples <= 0)
        return;

    seed = juce::jlimit (0, 9999, seed);

    for (int i = 0; i < numSamples; ++i)
    {
        const float u = (float) i / (float) numSamples;

        float v = 0.5f;

        switch (type)
        {
            case GenType::Chaos:      v = chaosAt (seed, u); break;
            case GenType::Neuro:      v = neuroAt (seed, u); break;
            case GenType::Reflector:  v = chaosAt (seed, u);
                                      if ((lane & 1) != 0) v = 1.0f - v;
                                      break;
            case GenType::SampleHold: v = sampleHoldAt (seed, u); break;
            case GenType::Drift:      v = driftAt (seed, u); break;
            case GenType::Fractal:    v = fractalAt (seed, u); break;
        }

        out[i] = clamp01 (v);
    }
}

//==============================================================================
LutBank::LutBank()
{
    for (int l = 0; l < kNumLanes; ++l)
    {
        active[(size_t) l].store (0);
        ack[(size_t) l].store (0);
        dirty[(size_t) l].store (false);
        pendingType[(size_t) l] = GenType::Chaos;
        pendingSeed[(size_t) l] = 137 * l + 11;
    }
    reset();
}

void LutBank::reset()
{
    std::array<GenType, kNumLanes> types {};
    std::array<int, kNumLanes> seeds {};

    for (int l = 0; l < kNumLanes; ++l)
    {
        types[(size_t) l] = GenType::Chaos;
        seeds[(size_t) l] = 137 * l + 11;
    }

    renderAll (types, seeds);
}

void LutBank::renderInto (int lane, int buffer, GenType type, int seed)
{
    renderGenerator (luts[(size_t) lane][(size_t) buffer].v.data(), kLutSize, type, seed, lane);
}

void LutBank::renderNow (int lane, GenType type, int seed)
{
    if (lane < 0 || lane >= kNumLanes)
        return;

    pendingType[(size_t) lane] = type;
    pendingSeed[(size_t) lane] = seed;

    const int a = active[(size_t) lane].load (std::memory_order_relaxed);
    const int k = ack[(size_t) lane].load (std::memory_order_relaxed);

    // Pick a buffer that is neither live nor acknowledged. With three buffers
    // this always exists, so publishing never has to wait for the audio thread.
    int target = -1;
    for (int i = 0; i < 3; ++i)
        if (i != a && i != k)
        {
            target = i;
            break;
        }

    if (target < 0)
        return;

    renderInto (lane, target, type, seed);
    active[(size_t) lane].store (target, std::memory_order_release);
    dirty[(size_t) lane].store (false, std::memory_order_relaxed);
}

void LutBank::requestRender (int lane, GenType type, int seed)
{
    renderNow (lane, type, seed);
}

void LutBank::pump()
{
    // Publishing is immediate now; kept for callers that used the old API.
}

void LutBank::renderAll (const std::array<GenType, kNumLanes>& types,
                         const std::array<int, kNumLanes>& seeds)
{
    for (int l = 0; l < kNumLanes; ++l)
    {
        const int a = active[(size_t) l].load (std::memory_order_relaxed);
        const int target = (a + 1) % 3;
        renderInto (l, target, types[(size_t) l], seeds[(size_t) l]);
        active[(size_t) l].store (target, std::memory_order_release);
        ack[(size_t) l].store (target, std::memory_order_relaxed);
        dirty[(size_t) l].store (false, std::memory_order_relaxed);
        pendingType[(size_t) l] = types[(size_t) l];
        pendingSeed[(size_t) l] = seeds[(size_t) l];
    }
}

bool LutBank::isPending (int lane) const noexcept
{
    juce::ignoreUnused (lane);
    return false;
}

} // namespace acna::automod
