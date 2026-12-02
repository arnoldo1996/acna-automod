#include "UI/Widgets.h"
#include "UI/Theme.h"
#include "Plugin/PluginProcessor.h"

namespace acna::automod
{

//==============================================================================
namespace
{
    void populateChoiceCombo (juce::AudioProcessorValueTreeState& state,
                              const juce::String& parameterId,
                              juce::ComboBox& combo)
    {
        combo.clear (juce::dontSendNotification);

        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (parameterId)))
            combo.addItemList (p->choices, 1);
    }
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state,
            const juce::String& parameterId,
            const juce::String& displayName,
            juce::Colour colourIn,
            const juce::String& suffixIn,
            int decimalsIn)
    : label (displayName), suffix (suffixIn), colour (colourIn), decimals (decimalsIn)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                juce::MathConstants<float>::pi * 2.8f, true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    slider.setColour (juce::Slider::thumbColourId, colour);
    slider.setName (displayName);
    slider.addListener (this);
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, parameterId, slider);

    const auto suffixCopy = suffix;
    const int dp = decimals;
    slider.textFromValueFunction = [suffixCopy, dp] (double value)
    {
        return juce::String (value, dp) + suffixCopy;
    };

    slider.repaint();
}

Knob::~Knob()
{
    slider.removeListener (this);
}

void Knob::resized()
{
    auto b = getLocalBounds();

    if (showLabel)
        b.removeFromBottom (11);

    b.removeFromTop (10);
    slider.setBounds (b);
}

void Knob::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    if (hovering)
    {
        g.setColour (colour.withAlpha (0.06f));
        g.fillRoundedRectangle (b.reduced (1.0f), 5.0f);
    }

    auto r = getLocalBounds();

    if (showLabel)
    {
        auto nameArea = r.removeFromBottom (11);
        g.setFont (theme::font (9.0f, true));
        g.setColour (hovering ? colour : theme::textDim);
        g.drawFittedText (label.toUpperCase(), nameArea, juce::Justification::centred, 1, 0.8f);
    }

    auto valueArea = r.removeFromTop (10);
    g.setFont (theme::mono (9.0f));
    g.setColour (colour.withAlpha (hovering ? 1.0f : 0.85f));
    g.drawFittedText (slider.getTextFromValue (slider.getValue()), valueArea,
                      juce::Justification::centred, 1, 0.8f);
}

void Knob::mouseEnter (const juce::MouseEvent&)
{
    hovering = true;
    repaint();
}

void Knob::mouseExit (const juce::MouseEvent&)
{
    hovering = false;
    repaint();
}

//==============================================================================
LabeledCombo::LabeledCombo (juce::AudioProcessorValueTreeState& state,
                            const juce::String& parameterId,
                            const juce::String& displayName,
                            juce::Colour colourIn)
    : colour (colourIn)
{
    name.setText (displayName.toUpperCase(), juce::dontSendNotification);
    name.setFont (theme::font (9.0f, true));
    name.setColour (juce::Label::textColourId, theme::textDim);
    name.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (name);

    combo.setJustificationType (juce::Justification::centredLeft);
    populateChoiceCombo (state, parameterId, combo);
    addAndMakeVisible (combo);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, parameterId, combo);
}

LabeledCombo::~LabeledCombo() = default;

void LabeledCombo::resized()
{
    auto b = getLocalBounds();
    name.setBounds (b.removeFromTop (12));
    combo.setBounds (b);
}

void LabeledCombo::paint (juce::Graphics& g)
{
    g.setColour (colour.withAlpha (0.7f));
    g.fillRect (0, 11, 14, 1);
}

//==============================================================================
ValueBox::ValueBox (juce::AudioProcessorValueTreeState& state,
                    const juce::String& parameterId,
                    const juce::String& displayName,
                    juce::Colour colourIn,
                    const juce::String& suffixIn,
                    int decimalsIn)
    : colour (colourIn)
{
    name.setText (displayName.toUpperCase(), juce::dontSendNotification);
    name.setFont (theme::font (9.0f, true));
    name.setColour (juce::Label::textColourId, theme::textDim);
    name.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (name);

    slider.setSliderStyle (juce::Slider::IncDecButtons);
    slider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 58, 20);
    slider.setColour (juce::Slider::textBoxTextColourId, theme::text);
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, parameterId, slider);

    const auto suffixCopy = suffixIn;
    const int dp = decimalsIn;
    slider.textFromValueFunction = [suffixCopy, dp] (double value)
    {
        return juce::String (value, dp) + suffixCopy;
    };
}

ValueBox::~ValueBox() = default;

void ValueBox::resized()
{
    auto b = getLocalBounds();
    name.setBounds (b.removeFromTop (12));
    slider.setBounds (b);
}

void ValueBox::paint (juce::Graphics& g)
{
    g.setColour (colour.withAlpha (0.7f));
    g.fillRect (0, 11, 14, 1);
}

//==============================================================================
LaneCurve::LaneCurve (AutomodProcessor& processor, int startLane)
    : proc (processor), lane (startLane)
{
    setInterceptsMouseClicks (false, false);
}

void LaneCurve::setLane (int newLane)
{
    lane = juce::jlimit (0, kNumLanes - 1, newLane);
    repaint();
}

void LaneCurve::refresh()
{
    repaint();
}

void LaneCurve::paint (juce::Graphics& g)
{
    auto outer = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (theme::inset);
    g.fillRoundedRectangle (outer, 3.0f);
    g.setColour (theme::line.withAlpha (0.8f));
    g.drawRoundedRectangle (outer, 3.0f, 1.0f);

    auto area = outer.reduced (4.0f, 4.0f);
    if (area.getWidth() <= 4.0f || area.getHeight() <= 4.0f)
        return;

    g.setColour (theme::line.withAlpha (0.35f));
    g.fillRect (area.getX(), area.getBottom() - area.getHeight() * 0.5f, area.getWidth(), 1.0f);

    for (int i = 1; i < 4; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / 4.0f;
        g.fillRect (x, area.getY(), 1.0f, area.getHeight());
    }

    const auto* lut = proc.bank.lut (lane);
    if (lut == nullptr)
        return;

    const bool on = proc.ph.lane[(size_t) lane].enabled() != nullptr
                 && proc.ph.lane[(size_t) lane].enabled()->load() > 0.5f;
    const auto colour = theme::laneColour (lane).withAlpha (on ? 1.0f : 0.35f);

    juce::Path curve;
    const int steps = juce::jlimit (48, 96, (int) area.getWidth());

    for (int i = 0; i <= steps; ++i)
    {
        const float u = (float) i / (float) steps;
        const float v = juce::jlimit (0.0f, 1.0f, LutBank::sampleLut (lut, u));
        const float x = area.getX() + u * area.getWidth();
        const float y = area.getBottom() - v * area.getHeight();

        if (i == 0)
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
    }

    g.setColour (colour);
    g.strokePath (curve, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    const float phase = juce::jlimit (0.0f, 1.0f, proc.shared.lanePhase[(size_t) lane].load());
    const float px = area.getX() + phase * area.getWidth();
    const float pv = juce::jlimit (0.0f, 1.0f,
                                   LutBank::sampleLut (lut, phase));
    const float py = area.getBottom() - pv * area.getHeight();

    g.setColour (colour.withAlpha (on ? 0.5f : 0.2f));
    g.fillRect (px, area.getY(), 1.0f, area.getHeight());
    g.setColour (colour);
    g.fillEllipse (juce::Rectangle<float> (3.5f, 3.5f).withCentre ({ px, py }));
}

//==============================================================================
MotionScope::MotionScope (AutomodProcessor& processor) : proc (processor) {}

void MotionScope::setSelectedLane (int lane)
{
    selected = juce::jlimit (0, kNumLanes - 1, lane);
    slowTick = 0;
    destText = proc.getLaneDestinationText (selected);
    repaint();
}

void MotionScope::refresh()
{
    if ((slowTick++ % 8) == 0)
        destText = proc.getLaneDestinationText (selected);

    repaint();
}

void MotionScope::drawCurve (juce::Graphics& g, int lane, juce::Rectangle<float> area,
                             float thickness, float alpha, bool filled)
{
    const auto* lut = proc.bank.lut (lane);
    if (lut == nullptr)
        return;

    const auto colour = theme::laneColour (lane).withMultipliedAlpha (alpha);
    const int steps = juce::jlimit (96, 192, (int) area.getWidth());

    juce::Path curve;
    for (int i = 0; i <= steps; ++i)
    {
        const float u = (float) i / (float) steps;
        const float v = juce::jlimit (0.0f, 1.0f, LutBank::sampleLut (lut, u));
        const float x = area.getX() + u * area.getWidth();
        const float y = area.getBottom() - v * area.getHeight();

        if (i == 0)
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
    }

    if (filled)
    {
        juce::Path fill (curve);
        fill.lineTo (area.getRight(), area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();

        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.18f), area.getCentreX(),
                                                 area.getY(),
                                                 colour.withAlpha (0.01f), area.getCentreX(),
                                                 area.getBottom(), false));
        g.fillPath (fill);
    }

    g.setColour (colour);
    g.strokePath (curve, juce::PathStrokeType (thickness, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
}

void MotionScope::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    theme::drawPlate (g, bounds, theme::inset, theme::line, 8.0f);

    auto inner = bounds.reduced (10.0f, 8.0f);
    if (inner.getWidth() <= 8.0f || inner.getHeight() <= 8.0f)
        return;

    auto header = inner.removeFromTop (18.0f);
    auto area = inner;

    const auto colour = theme::laneColour (selected);

    {
        const int gen = juce::jlimit (0, kNumGenerators - 1,
                                      (int) proc.ph.lane[(size_t) selected].gen()->load());
        const auto genName = juce::StringArray::fromTokens (kGeneratorNames, ",", "")
                                 [juce::jlimit (0, kNumGenerators - 1, gen)];

        auto left = header.removeFromLeft (240.0f).toNearestInt();

        g.setFont (theme::font (10.0f, true));
        g.setColour (colour);
        g.drawText ("LANE " + juce::String (selected + 1) + "  /  " + genName.toUpperCase(),
                    left, juce::Justification::centredLeft, true);

        g.setFont (theme::mono (9.0f));
        g.setColour (theme::textDim);
        g.drawFittedText (destText, header.toNearestInt(),
                          juce::Justification::centredRight, 1, 0.85f);
    }

    g.setColour (theme::line.withAlpha (0.5f));
    g.fillRect (area.getX(), area.getY() - 1.0f, area.getWidth(), 1.0f);

    // grid
    g.setColour (theme::line.withAlpha (0.35f));

    for (int i = 1; i < 8; ++i)
    {
        const float y = area.getY() + area.getHeight() * (float) i / 8.0f;
        g.fillRect (area.getX(), y, area.getWidth(), 1.0f);
    }

    for (int i = 1; i < 16; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / 16.0f;
        g.fillRect (x, area.getY(), 1.0f, area.getHeight());
    }

    g.setColour (theme::lineStrong.withAlpha (0.55f));
    g.fillRect (area.getX(), area.getY() + area.getHeight() * 0.5f, area.getWidth(), 1.0f);

    // ghosted other lanes
    for (int l = 0; l < kNumLanes; ++l)
        if (l != selected)
            drawCurve (g, l, area, 1.0f, 0.10f, false);

    // selected lane
    const bool on = proc.ph.lane[(size_t) selected].enabled() != nullptr
                 && proc.ph.lane[(size_t) selected].enabled()->load() > 0.5f;
    drawCurve (g, selected, area, 2.0f, on ? 1.0f : 0.35f, true);

    // playhead
    const float phase = juce::jlimit (0.0f, 1.0f, proc.shared.lanePhase[(size_t) selected].load());
    const float x = area.getX() + phase * area.getWidth();

    g.setColour (colour.withAlpha (0.45f));
    g.fillRect (x, area.getY(), 1.2f, area.getHeight());

    if (const auto* lut = proc.bank.lut (selected))
    {
        const float v = juce::jlimit (0.0f, 1.0f, LutBank::sampleLut (lut, phase));
        const float y = area.getBottom() - v * area.getHeight();

        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, y }));
        g.setColour (theme::bg);
        g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre ({ x, y }));
    }
}

//==============================================================================
StereoMeter::StereoMeter (AutomodProcessor& processor) : proc (processor)
{
    setInterceptsMouseClicks (false, false);
}

void StereoMeter::refresh()
{
    const float a = proc.shared.peakL.load();
    const float b = proc.shared.peakR.load();

    l = juce::jmax (a, l * 0.8f);
    r = juce::jmax (b, r * 0.8f);
    repaint();
}

void StereoMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    const float h = (b.getHeight() - 3.0f) * 0.5f;

    auto drawBar = [&g] (juce::Rectangle<float> bar, float level)
    {
        g.setColour (theme::inset);
        g.fillRoundedRectangle (bar, 2.0f);

        const float v = juce::jlimit (0.0f, 1.0f, level);
        if (v <= 0.001f)
            return;

        auto filled = bar.withWidth (bar.getWidth() * v);

        juce::ColourGradient grad (theme::accent, bar.getX(), 0.0f,
                                   theme::danger, bar.getRight(), 0.0f, false);
        grad.addColour (0.72, theme::amber);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (filled, 2.0f);
    };

    drawBar (b.withHeight (h), l);
    drawBar (b.withTop (b.getY() + h + 3.0f), r);
}

//==============================================================================
namespace ui
{
    void styleActionButton (juce::TextButton& button, juce::Colour onColour, float cut)
    {
        button.setColour (juce::TextButton::buttonColourId, theme::panelAlt);
        button.setColour (juce::TextButton::buttonOnColourId, onColour);
        button.setColour (juce::TextButton::textColourOffId, theme::textDim);
        button.setColour (juce::TextButton::textColourOnId, theme::ink);
        button.setColour (juce::ComboBox::outlineColourId, theme::line);
        button.getProperties().set ("cut", cut);
    }

    void stylePowerButton (juce::TextButton& button, juce::Colour onColour)
    {
        styleActionButton (button, onColour);
        button.setClickingTogglesState (true);
        button.setButtonText ("ON");
    }
}

} // namespace acna::automod
