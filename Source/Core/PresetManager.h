#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace acna::automod
{

class AutomodProcessor;

//==============================================================================
/** User presets live in <Documents>/ACNA Audio/AUTOMOD/Presets and use the
    native .automod extension. Factory motions are compiled in and are applied
    without touching the hosted chain. */
class PresetManager
{
public:
    explicit PresetManager (AutomodProcessor& processor);

    juce::File folder() const;
    juce::StringArray listUserPresets() const;

    bool saveUserPreset (const juce::String& name, juce::String& error);
    bool loadUserPreset (const juce::File& file, juce::String& error);
    bool deleteUserPreset (const juce::File& file);

    static juce::String sanitiseName (const juce::String& name);
    static juce::File fileForName (const juce::String& name);

private:
    AutomodProcessor& owner;

    JUCE_DECLARE_NON_COPYABLE (PresetManager)
};

} // namespace acna::automod
