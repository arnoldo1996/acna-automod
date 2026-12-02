#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace acna::automod
{

//==============================================================================
/** A top-level window that owns a hosted plug-in's editor. The editor is
    deleted before the hosted instance is purged (see PluginHost::retired). */
class HostWindow final : public juce::DocumentWindow
{
public:
    HostWindow (juce::AudioPluginInstance& instance, const juce::String& windowTitle);
    ~HostWindow() override;

    void closeButtonPressed() override { setVisible (false); }

    juce::AudioPluginInstance& getInstance() noexcept { return instance; }

private:
    juce::AudioPluginInstance& instance;

    JUCE_DECLARE_NON_COPYABLE (HostWindow)
};

} // namespace acna::automod
