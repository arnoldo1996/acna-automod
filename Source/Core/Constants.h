#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace acna::automod
{

//==============================================================================
inline constexpr int kNumLanes  = 8;
inline constexpr int kNumSlots  = 4;
inline constexpr int kLutSize   = 4096;
inline constexpr int kMaxBlock  = 2048;
inline constexpr int kMaxParams = 2048;

// Suite-wide DSP constants (ACNA_STANDARDS.md section 3).
inline constexpr double kAcnaSmoothingSeconds = 0.02;
inline constexpr float  kAcnaMinDecibels      = -100.0f;
inline constexpr float  kAcnaDenormalGuard    = 1.0e-20f;
inline constexpr int    kAcnaMaxChannels      = 2;

// Product identity.
inline constexpr const char* kProduct     = "AUTOMOD";
inline constexpr const char* kProductFull = "ACNA AUTOMOD";
inline constexpr const char* kPresetExt   = ".automod";

//==============================================================================
// Tempo divisions: 16 choices. beatsPerCycle is the musical length of one LUT
// cycle at 4/4. 1/1 is a whole note (4 beats); a bar is also 4 beats.
inline constexpr const char* kDivisionNames =
    "1/4,1/8,1/16,1/32,1/4.,1/8.,1/16.,1/4T,1/8T,1/16T,1/2,1/1,2 Bar,4 Bar,8 Bar,16 Bar";

float beatsPerCycle (int division) noexcept;
inline int   numDivisions() noexcept { return 16; }

// Generator names, order defines the choice parameter.
inline constexpr const char* kGeneratorNames =
    "Chaos,Neuro,Reflector,S & H,Drift,Fractal";
inline constexpr int kNumGenerators = 6;

enum class GenType : int
{
    Chaos = 0, Neuro, Reflector, SampleHold, Drift, Fractal
};

inline constexpr const char* kPolarityNames = "Unipolar,Invert,Bipolar";
enum class Polarity : int { Unipolar = 0, Invert, Bipolar };

//==============================================================================
/** Safe clamp used across the generator and control paths. */
inline float clamp01 (float v) noexcept { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

inline float dbToGain (float db) noexcept
{
    return db <= kAcnaMinDecibels ? 0.0f : std::pow (10.0f, db * 0.05f);
}

} // namespace acna::automod
