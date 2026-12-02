#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>

#include "Core/Params.h"
#include "Core/PresetManager.h"
#include "Mod/Generator.h"
#include "Mod/LaneEngine.h"
#include "Host/PluginHost.h"

namespace acna::automod
{

//==============================================================================
class AutomodProcessor final : public juce::AudioProcessor,
                               private juce::AsyncUpdater
{
public:
    AutomodProcessor();
    ~AutomodProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return kProductFull; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    // Message-thread actions used by the editor and by host automation.
    //==========================================================================
    void applyGenerator (int genIndex);
    void randomiseAll (bool scatterRoutes);
    void mutate();
    void prism();
    void scatterRoutes();

    void setLaneDestination (int lane, int slot, int paramIndex, bool captureBase);
    void captureLaneBase (int lane);
    void refreshLaneLut (int lane);
    void refreshAllLuts();

    bool loadPluginIntoSlot (int slot, const juce::PluginDescription& desc, juce::String& error);
    void unloadSlot (int slot);

    int  getNumFactoryMotions() const;
    juce::String getFactoryMotionName (int index) const;
    void loadFactoryMotion (int index);
    int  getCurrentFactoryMotion() const noexcept { return currentFactory; }

    juce::String getLaneDestinationText (int lane) const;
    juce::String getParamText (int slot, int paramIndex) const;

    void setPlainValue (const juce::String& parameterId, float plainValue);
    float getPlainValue (const juce::String& parameterId) const;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;
    ParamHandles ph;
    Shared         shared;
    LutBank        bank;
    LaneEngine     laneEngine;
    PluginHost     host;
    PresetManager  presets;

private:
    //==========================================================================
    void handleAsyncUpdate() override;

    void updateTriggers() noexcept;
    void fillSnapshots (LaneSnapshot* snaps) noexcept;
    void applyModulation (const LaneSnapshot* snaps) noexcept;
    void processChain (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, int numSamples);
    void sanitiseBuffer (juce::AudioBuffer<float>& buffer, int numSamples) noexcept;

    void captureBasesForSlot (int slot);
    void regenerateDirtyLuts();
    void publishLaneValues();

    void saveStateToTree (juce::ValueTree& root);
    void loadStateFromTree (const juce::ValueTree& tree);

    //==========================================================================
    juce::AudioBuffer<float> chainBuffer;
    std::array<juce::MidiBuffer, kNumSlots> slotMidi;

    std::atomic<int>          pendingAction { (int) PendingAction::None };
    std::atomic<juce::uint32> lutDirtyMask { 0u };

    bool prevGenerate = false, prevRandomise = false, prevMutate = false,
         prevPrism = false, prevRoute = false;

    std::array<int, kNumLanes> lastGen  {};
    std::array<int, kNumLanes> lastSeed {};

    double sr = 48000.0;
    int    currentFactory = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutomodProcessor)
};

} // namespace acna::automod
