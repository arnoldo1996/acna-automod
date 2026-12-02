#pragma once

#include <juce_core/juce_core.h>

namespace acna::automod::param
{

//==============================================================================
// Global parameters. Every value the user can reach is an APVTS parameter so
// it can be automated, saved and randomised.
//==============================================================================
inline constexpr const char* gAmount        = "g_amount";        // 0..100 %
inline constexpr const char* gRate          = "g_rate";          // 0.25..4x
inline constexpr const char* gSmooth        = "g_smooth";        // 0..250 ms
inline constexpr const char* gSeed          = "g_seed";          // 0..9999
inline constexpr const char* gInput         = "g_input";         // -24..+24 dB
inline constexpr const char* gOutput        = "g_output";        // -24..+24 dB
inline constexpr const char* gBypass        = "g_bypass";
inline constexpr const char* gTempoSync     = "g_tempo_sync";
inline constexpr const char* gBpm           = "g_bpm";           // standalone / free-run
inline constexpr const char* gGenPreset     = "g_gen_preset";    // 0..3 generator to stamp
inline constexpr const char* gTrigGenerate  = "g_trig_generate";
inline constexpr const char* gTrigRandomise = "g_trig_randomise";
inline constexpr const char* gTrigMutate    = "g_trig_mutate";
inline constexpr const char* gTrigPrism     = "g_trig_prism";
inline constexpr const char* gTrigRoute     = "g_trig_route";

//==============================================================================
// Per-slot chain parameters.
//==============================================================================
inline constexpr const char* sEnabled = "s%d_enabled";
inline constexpr const char* sGain    = "s%d_gain";

inline juce::String slotId (const char* pattern, int slot)
{
    return juce::String::formatted (pattern, slot + 1);
}

//==============================================================================
// Per-lane parameters.
//==============================================================================
inline constexpr const char* lEnabled  = "l%d_enabled";
inline constexpr const char* lGen      = "l%d_gen";
inline constexpr const char* lRate     = "l%d_rate";
inline constexpr const char* lDepth    = "l%d_depth";
inline constexpr const char* lBase     = "l%d_base";
inline constexpr const char* lPhase    = "l%d_phase";
inline constexpr const char* lPolarity = "l%d_polarity";
inline constexpr const char* lSmooth   = "l%d_smooth";
inline constexpr const char* lSeed     = "l%d_seed";
inline constexpr const char* lSlot     = "l%d_slot";
inline constexpr const char* lParam    = "l%d_param";

inline juce::String laneId (const char* pattern, int lane)
{
    return juce::String::formatted (pattern, lane + 1);
}

} // namespace acna::automod::param
