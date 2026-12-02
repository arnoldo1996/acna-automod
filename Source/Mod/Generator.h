#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include "Core/Constants.h"

namespace acna::automod
{

//==============================================================================
/** Deterministic curve generators.

    Every lane owns a pre-rendered LUT. Renders happen on the message thread
    (a few hundred microseconds for all eight lanes) and are double-buffered so
    the audio thread can read a stable curve without locks or allocation.
*/
void renderGenerator (float* out, int numSamples, GenType type, int seed, int lane) noexcept;

//==============================================================================
/** Eight lanes of double-buffered generator LUTs.

    Message-thread API: requestNow(), renderNow(), pump().
    Audio-thread API: lut(), acknowledge().
*/
class LutBank
{
public:
    LutBank();

    void reset();

    // --- message thread ----------------------------------------------------
    /** Writes a fresh LUT immediately if the audio thread is not reading the
        back buffer; otherwise records the request for pump(). */
    void renderNow (int lane, GenType type, int seed);
    void requestRender (int lane, GenType type, int seed);
    void pump();

    /** Forces all eight lanes to be published (safe before audio starts). */
    void renderAll (const std::array<GenType, kNumLanes>& types,
                    const std::array<int, kNumLanes>& seeds);

    bool isPending (int lane) const noexcept;

    // --- audio thread ------------------------------------------------------
    const float* lut (int lane) const noexcept
    {
        return luts[(size_t) lane][(size_t) active[(size_t) lane].load (std::memory_order_relaxed)].v.data();
    }

    /** Called once per block so the message thread knows which buffer is live. */
    void acknowledge() noexcept
    {
        for (int i = 0; i < kNumLanes; ++i)
            ack[(size_t) i].store (active[(size_t) i].load (std::memory_order_relaxed),
                                   std::memory_order_relaxed);
    }

    static float sampleLut (const float* lut, float u) noexcept
    {
        const float x = juce::jlimit (0.0f, 0.9999f, u) * (float) (kLutSize - 1);
        const int   i = (int) x;
        const float f = x - (float) i;
        return lut[i] + (lut[(size_t) i + 1] - lut[i]) * f;
    }

private:
    struct Lut { std::array<float, kLutSize> v {}; };

    // Three buffers: the audio thread may still be reading the acknowledged
    // buffer while the message thread publishes into either of the other two.
    std::array<std::array<Lut, 3>, kNumLanes> luts;
    std::array<std::atomic<int>,  kNumLanes> active {};
    std::array<std::atomic<int>,  kNumLanes> ack {};
    std::array<std::atomic<bool>, kNumLanes> dirty {};

    std::array<GenType, kNumLanes> pendingType {};
    std::array<int, kNumLanes>     pendingSeed {};

    void renderInto (int lane, int buffer, GenType type, int seed);

    JUCE_DECLARE_NON_COPYABLE (LutBank)
};

} // namespace acna::automod
