#include "UI/LaneStrip.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"
#include "Core/ParamIDs.h"

namespace acna::automod
{

LaneStrip::LaneStrip (AutomodProcessor& processor, int laneIndex)
    : proc (processor),
      lane (laneIndex),
      curve (processor, laneIndex),
      base (processor.apvts, param::laneId (param::lBase, laneIndex), "Base",
            theme::laneColour (laneIndex), {}, 2),
      depth (processor.apvts, param::laneId (param::lDepth, laneIndex), "Depth",
             theme::laneColour (laneIndex), "%", 0)
{
    ui::stylePowerButton (power, theme::laneColour (lane));
    power.setButtonText ("ON");
    power.setTooltip ("Enable lane " + juce::String (lane + 1));
    addAndMakeVisible (power);

    indexLabel.setText (juce::String (lane + 1).paddedLeft ('0', 2), juce::dontSendNotification);
    indexLabel.setFont (theme::titleFont (13.0f));
    indexLabel.setColour (juce::Label::textColourId, theme::laneColour (lane));
    indexLabel.setJustificationType (juce::Justification::centred);
    indexLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (indexLabel);

    gen.setJustificationType (juce::Justification::centredLeft);

    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (
            processor.apvts.getParameter (param::laneId (param::lGen, lane))))
        gen.addItemList (p->choices, 1);

    addAndMakeVisible (gen);

    addAndMakeVisible (curve);

    dest.setButtonText ("Unmapped");
    ui::styleActionButton (dest, theme::laneColour (lane));
    dest.onClick = [this]
    {
        if (onDestinationClicked)
            onDestinationClicked (lane);
    };
    addAndMakeVisible (dest);

    addAndMakeVisible (base);
    addAndMakeVisible (depth);

    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, param::laneId (param::lEnabled, lane), power);

    genAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, param::laneId (param::lGen, lane), gen);

    addMouseListener (this, true);

    lastGen = (int) *proc.ph.lane[(size_t) lane].gen();
    lastSeed = (int) *proc.ph.lane[(size_t) lane].seed();
}

LaneStrip::~LaneStrip()
{
    removeMouseListener (this);
}

void LaneStrip::setSelected (bool shouldBeSelected)
{
    if (selected != shouldBeSelected)
    {
        selected = shouldBeSelected;
        repaint();
    }
}

void LaneStrip::refresh()
{
    // Destination text calls into the hosted plug-in for formatting, so only
    // refresh it a few times per second. The curve itself updates every tick.
    if ((slowTick++ % 8) == 0)
    {
        const auto text = proc.getLaneDestinationText (lane);

        if (dest.getButtonText() != text)
            dest.setButtonText (text);
    }

    const int g = (int) *proc.ph.lane[(size_t) lane].gen();
    const int s = (int) *proc.ph.lane[(size_t) lane].seed();

    if (g != lastGen || s != lastSeed)
    {
        lastGen = g;
        lastSeed = s;
        proc.refreshLaneLut (lane);
    }

    curve.refresh();
}

void LaneStrip::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);

    theme::drawPlate (g, b, selected ? theme::panelAlt : theme::panel,
                      selected ? theme::laneColour (lane).withAlpha (0.65f) : theme::line, 6.0f);

    if (selected)
    {
        g.setColour (theme::laneColour (lane).withAlpha (0.05f));
        g.fillRoundedRectangle (b.reduced (1.0f), 5.0f);
    }

    g.setColour (theme::laneColour (lane).withAlpha (selected ? 1.0f : 0.5f));
    g.fillRect (juce::Rectangle<float> (b.getX() + 3.0f, b.getY() + 7.0f,
                                        2.0f, b.getHeight() - 14.0f));
}

void LaneStrip::resized()
{
    auto b = getLocalBounds().reduced (5, 4);

    power.setBounds (b.removeFromLeft (26).reduced (0, 10));
    b.removeFromLeft (4);
    indexLabel.setBounds (b.removeFromLeft (24));

    b.removeFromLeft (4);
    gen.setBounds (b.removeFromLeft (82).withSizeKeepingCentre (82, 22));

    b.removeFromLeft (5);
    curve.setBounds (b.removeFromLeft (106).withSizeKeepingCentre (106, 38));

    b.removeFromLeft (6);
    depth.setBounds (b.removeFromRight (52));
    b.removeFromRight (3);
    base.setBounds (b.removeFromRight (52));
    b.removeFromRight (6);

    dest.setBounds (b.withSizeKeepingCentre (juce::jmax (40, b.getWidth()), 24));
}

void LaneStrip::mouseDown (const juce::MouseEvent&)
{
    if (onSelected)
        onSelected (lane);
}

} // namespace acna::automod
