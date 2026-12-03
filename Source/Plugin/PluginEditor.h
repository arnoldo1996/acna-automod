#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

#include "Core/Constants.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"
#include "UI/LaneStrip.h"
#include "UI/BrowserPanel.h"
#include "UI/HostWindow.h"

namespace acna::automod
{

class AutomodProcessor;
class ChainSlotRow;

//==============================================================================
class AutomodEditor final : public juce::AudioProcessorEditor,
                            private juce::Timer,
                            private theme::BrandPaletteBootstrap
{
public:
    explicit AutomodEditor (AutomodProcessor& processor);
    ~AutomodEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Used by the documentation snapshot tool; runs one UI refresh pass. */
    void prepareSnapshot();

private:
    void timerCallback() override;

    void selectLane (int lane);
    void bindInspector (int lane);
    void layoutInspector();

    void showDestinationMenu (int lane);

    void openBrowser (int slot);
    void openHostEditor (int slot);
    void unloadSlot (int slot);

    void rebuildPresetList (int selectId = -1);
    void savePresetDialog();
    void loadUserPreset (int userIndex);
    void refreshStatus();

    juce::Rectangle<int> panelContent (juce::Rectangle<int> panel) const;

    //==========================================================================
    AutomodProcessor& proc;

    theme::AutomodLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 700 };

    juce::ComboBox   presetCombo;
    juce::TextButton saveButton { "SAVE" };
    juce::TextButton randomButton { "RANDOMISE" };
    juce::TextButton mutateButton { "MUTATE" };
    juce::TextButton prismButton { "PRISM" };
    juce::TextButton scatterButton { "SCATTER" };
    std::array<juce::TextButton, 4> genButtons;

    MotionScope scope;

    juce::Label      inspectorLaneLabel;
    juce::TextButton destButton { "Unmapped" };
    juce::TextButton capButton { "CAP" };

    std::unique_ptr<LabeledCombo> genCombo;
    std::unique_ptr<LabeledCombo> rateCombo;
    std::unique_ptr<LabeledCombo> polCombo;
    std::unique_ptr<Knob>         baseKnob;
    std::unique_ptr<Knob>         depthKnob;
    std::unique_ptr<Knob>         phaseKnob;
    std::unique_ptr<Knob>         smoothKnob;
    std::unique_ptr<ValueBox>     seedBox;

    Knob     amountKnob;
    Knob     rateKnob;
    Knob     globalSmoothKnob;
    Knob     inputKnob;
    Knob     outputKnob;
    ValueBox bpmBox;
    ValueBox seedBoxGlobal;

    juce::TextButton bypassButton { "BYPASS" };
    juce::TextButton syncButton   { "SYNC" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment;

    StereoMeter meter;

    std::array<std::unique_ptr<ChainSlotRow>, kNumSlots> slotRows;
    std::array<std::unique_ptr<LaneStrip>, kNumLanes>    strips;

    BrowserPanel browser;
    std::array<std::unique_ptr<HostWindow>, kNumSlots> hostWindows;

    juce::Label statusLabel;

    juce::StringArray userPresets;
    bool suppressPresetChange = false;

    int selectedLane = 0;
    int inspectorLane = -1;
    int slowTick = 0;

    juce::Rectangle<int> topBarBounds;
    juce::Rectangle<int> scopeBounds;
    juce::Rectangle<int> inspectorBounds;
    juce::Rectangle<int> laneDeckBounds;
    juce::Rectangle<int> globalBounds;
    juce::Rectangle<int> chainBounds;
    juce::Rectangle<int> statusBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutomodEditor)
};

} // namespace acna::automod
