#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

namespace acna::automod
{

class AutomodProcessor;

//==============================================================================
/** Rotary knob with an attached APVTS parameter, a value readout and a name. */
class Knob final : public juce::Component,
                   private juce::Slider::Listener
{
public:
    Knob (juce::AudioProcessorValueTreeState& state,
          const juce::String& parameterId,
          const juce::String& displayName,
          juce::Colour colour,
          const juce::String& suffix = {},
          int decimals = 0);

    ~Knob() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    juce::Slider& getSlider() noexcept { return slider; }
    void setLabelVisible (bool shouldBeVisible) { showLabel = shouldBeVisible; repaint(); }

private:
    juce::Slider slider;
    juce::String label;
    juce::String suffix;
    juce::Colour colour;
    int decimals = 0;
    bool showLabel = true;
    bool hovering = false;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    void sliderValueChanged (juce::Slider*) override { repaint(); }

    JUCE_DECLARE_NON_COPYABLE (Knob)
};

//==============================================================================
/** Labelled combo box attached to a choice parameter. */
class LabeledCombo final : public juce::Component
{
public:
    LabeledCombo (juce::AudioProcessorValueTreeState& state,
                  const juce::String& parameterId,
                  const juce::String& displayName,
                  juce::Colour colour);

    ~LabeledCombo() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    juce::ComboBox& getCombo() noexcept { return combo; }

private:
    juce::Label  name;
    juce::ComboBox combo;
    juce::Colour colour;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE (LabeledCombo)
};

//==============================================================================
/** Compact numeric field (inc/dec) attached to an integer parameter. */
class ValueBox final : public juce::Component
{
public:
    ValueBox (juce::AudioProcessorValueTreeState& state,
              const juce::String& parameterId,
              const juce::String& displayName,
              juce::Colour colour,
              const juce::String& suffix = {},
              int decimals = 0);

    ~ValueBox() override;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::Label name;
    juce::Slider slider;
    juce::Colour colour;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE (ValueBox)
};

//==============================================================================
/** Small curve preview for a lane. The parent editor calls refresh(). */
class LaneCurve final : public juce::Component
{
public:
    LaneCurve (AutomodProcessor& processor, int lane);

    void setLane (int newLane);
    void refresh();

    void paint (juce::Graphics&) override;

private:
    AutomodProcessor& proc;
    int lane = 0;

    JUCE_DECLARE_NON_COPYABLE (LaneCurve)
};

//==============================================================================
/** Large selected-lane curve display with the other lanes ghosted behind it. */
class MotionScope final : public juce::Component
{
public:
    explicit MotionScope (AutomodProcessor& processor);

    void setSelectedLane (int lane);
    void refresh();

    void paint (juce::Graphics&) override;

private:
    AutomodProcessor& proc;
    int selected = 0;
    int slowTick = 0;
    juce::String destText;

    void drawCurve (juce::Graphics&, int lane, juce::Rectangle<float> area,
                    float thickness, float alpha, bool filled);

    JUCE_DECLARE_NON_COPYABLE (MotionScope)
};

//==============================================================================
class StereoMeter final : public juce::Component
{
public:
    explicit StereoMeter (AutomodProcessor& processor);

    void refresh();
    void paint (juce::Graphics&) override;

private:
    AutomodProcessor& proc;
    float l = 0.0f, r = 0.0f;

    JUCE_DECLARE_NON_COPYABLE (StereoMeter)
};

//==============================================================================
namespace ui
{
    void styleActionButton (juce::TextButton&, juce::Colour onColour, float cut = 4.5f);
    void stylePowerButton (juce::TextButton&, juce::Colour onColour);
}

} // namespace acna::automod
