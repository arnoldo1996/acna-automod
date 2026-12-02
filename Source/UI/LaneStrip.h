#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

#include "UI/Widgets.h"

namespace acna::automod
{

class AutomodProcessor;

//==============================================================================
/** One row of the lane deck: power, generator, curve preview, destination,
    base and depth. */
class LaneStrip final : public juce::Component
{
public:
    LaneStrip (AutomodProcessor& processor, int lane);
    ~LaneStrip() override;

    void refresh();
    void setSelected (bool shouldBeSelected);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void (int)> onSelected;
    std::function<void (int)> onDestinationClicked;

    int getLane() const noexcept { return lane; }

private:
    AutomodProcessor& proc;
    const int lane;

    juce::TextButton power;
    juce::Label      indexLabel;
    juce::ComboBox   gen;
    LaneCurve        curve;
    juce::TextButton dest;
    Knob             base;
    Knob             depth;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genAttachment;

    bool selected = false;
    int  lastGen = -1;
    int  lastSeed = -1;
    int  slowTick = 0;

    JUCE_DECLARE_NON_COPYABLE (LaneStrip)
};

} // namespace acna::automod
