#include "UI/Theme.h"

namespace acna::automod::theme
{

//==============================================================================
void drawPlate (juce::Graphics& g, juce::Rectangle<float> b,
                juce::Colour fill, juce::Colour outline, float cut)
{
    if (b.getWidth() <= 0.0f || b.getHeight() <= 0.0f)
        return;

    const float c = juce::jmin (cut, juce::jmin (b.getWidth(), b.getHeight()) * 0.5f);

    juce::Path p;
    p.startNewSubPath (b.getX() + c, b.getY());
    p.lineTo (b.getRight() - c, b.getY());
    p.lineTo (b.getRight(), b.getY() + c);
    p.lineTo (b.getRight(), b.getBottom() - c);
    p.lineTo (b.getRight() - c, b.getBottom());
    p.lineTo (b.getX() + c, b.getBottom());
    p.lineTo (b.getX(), b.getBottom() - c);
    p.lineTo (b.getX(), b.getY() + c);
    p.closeSubPath();

    g.setColour (fill);
    g.fillPath (p);

    if (outline.getAlpha() > 0)
    {
        g.setColour (outline);
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> b,
                const juce::String& title, juce::Colour edge)
{
    drawPlate (g, b, panel, line, 9.0f);

    if (title.isNotEmpty())
    {
        auto header = b.removeFromTop (22.0f);
        g.setColour (panelAlt.withAlpha (0.55f));
        g.fillRect (header.reduced (1.0f, 0.0f));

        g.setColour (edge.getAlpha() > 0 ? edge : accentDim);
        g.fillRect (header.getX() + 1.0f, header.getY(), 2.5f, header.getHeight());

        g.setFont (titleFont (10.5f));
        g.setColour (edge.getAlpha() > 0 ? edge : accent);
        g.drawText (title.toUpperCase(), header.reduced (10.0f, 0.0f),
                    juce::Justification::centredLeft, true);
    }
}

void drawChip (juce::Graphics& g, juce::Rectangle<int> b, const juce::String& label,
               juce::Colour colour, bool filled)
{
    auto r = b.toFloat();

    if (filled)
    {
        g.setColour (colour.withAlpha (0.18f));
        g.fillRoundedRectangle (r, 3.0f);
    }

    g.setColour (colour.withAlpha (filled ? 0.9f : 0.7f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    g.setFont (font (10.0f, true));
    g.setColour (colour);
    g.drawText (label.toUpperCase(), b.reduced (6, 0), juce::Justification::centred, true);
}

//==============================================================================
AutomodLookAndFeel::AutomodLookAndFeel()
{
    refreshColours();
}

void AutomodLookAndFeel::refreshColours()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::TextButton::buttonColourId, panelAlt);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, textDim);
    setColour (juce::TextButton::textColourOnId, ink);
    setColour (juce::ComboBox::backgroundColourId, panelAlt);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accentDim);
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, inset);
    setColour (juce::Slider::textBoxOutlineColourId, line);
    setColour (juce::Slider::thumbColourId, accent);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ScrollBar::thumbColourId, lineStrong);
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);
}

void AutomodLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float pos, float startAngle, float endAngle,
                                           juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = size * 0.5f - 5.0f;

    if (radius <= 2.0f)
        return;

    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto onColour = slider.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                         startAngle, endAngle, true);
    g.setColour (line);
    g.strokePath (track, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                         startAngle, angle, true);
    g.setColour (onColour);
    g.strokePath (value, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    const float inner = radius - 5.0f;
    g.setColour (panelAlt);
    g.fillEllipse (juce::Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (centre));

    g.setColour (lineStrong.withAlpha (0.8f));
    g.drawEllipse (juce::Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (centre), 1.0f);

    juce::Path pointer;
    pointer.startNewSubPath (centre.x, centre.y - inner * 0.30f);
    pointer.lineTo (centre.x, centre.y - inner * 0.86f);
    g.setColour (onColour.brighter (0.15f));
    g.strokePath (pointer, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));

    g.setColour (onColour);
    g.fillEllipse (juce::Rectangle<float> (3.5f, 3.5f).withCentre (centre));
}

void AutomodLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                               const juce::Colour& background,
                                               bool highlighted, bool down)
{
    juce::ignoreUnused (background);

    const bool on = button.getToggleState();
    const auto onColour = button.findColour (juce::TextButton::buttonOnColourId);
    const auto base = on ? onColour
                         : (down ? panelAlt.brighter (0.10f)
                                 : (highlighted ? panelAlt.brighter (0.05f) : panelAlt));
    const auto edge = on ? onColour.brighter (0.35f)
                         : (highlighted ? lineStrong : line);

    drawPlate (g, button.getLocalBounds().toFloat().reduced (0.5f), base, edge, 4.5f);

    if (! on && button.isEnabled())
    {
        g.setColour (juce::Colours::white.withAlpha (down ? 0.03f : 0.015f));
        g.fillRect (button.getLocalBounds().toFloat().reduced (3.0f, 1.0f));
    }
}

void AutomodLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                         bool highlighted, bool down)
{
    juce::ignoreUnused (highlighted, down);

    const bool on = button.getToggleState();
    g.setFont (font (juce::jlimit (9.0f, 12.0f, (float) button.getHeight() * 0.32f), true));
    g.setColour (on ? ink : (button.isEnabled() ? textDim : textOff));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (5, 1),
                      juce::Justification::centred, 1, 0.9f);
}

void AutomodLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                                       int, int, int, int, juce::ComboBox& box)
{
    drawPlate (g, juce::Rectangle<float> (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f),
               panelAlt, isButtonDown ? accentDim : line, 4.0f);

    juce::Path chevron;
    const float cx = (float) width - 12.0f;
    const float cy = (float) height * 0.5f;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
    chevron.lineTo (cx, cy + 2.0f);
    chevron.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (box.isEnabled() ? textDim : textOff);
    g.strokePath (chevron, juce::PathStrokeType (1.4f));
}

void AutomodLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 22, box.getHeight() - 2);
    label.setFont (font (juce::jlimit (9.5f, 12.5f, (float) box.getHeight() * 0.34f)));
    label.setColour (juce::Label::textColourId, text);
}

void AutomodLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    g.setColour (panel);
    g.fillRect (r);
    g.setColour (lineStrong);
    g.drawRect (r, 1.0f);
    g.setColour (accent.withAlpha (0.5f));
    g.fillRect (0.0f, 0.0f, (float) width, 2.0f);
}

void AutomodLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                                            bool isSeparator, bool isActive, bool isHighlighted,
                                            bool isTicked, bool hasSubMenu,
                                            const juce::String& itemText,
                                            const juce::String& shortcutKeyText,
                                            const juce::Drawable* icon,
                                            const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (line);
        g.fillRect (area.reduced (7, 0).removeFromTop (1));
        return;
    }

    auto r = area.reduced (2, 0);

    if (isHighlighted && isActive)
    {
        g.setColour (accent.withAlpha (0.16f));
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
        g.setColour (accent);
        g.fillRect (r.getX(), r.getY() + 2, 2, r.getHeight() - 4);
    }

    g.setColour (isActive ? (textColour != nullptr ? *textColour : theme::text) : theme::textOff);
    g.setFont (font (12.0f, isHighlighted));
    g.drawFittedText (itemText, r.reduced (10, 0), juce::Justification::centredLeft, 1, 0.9f);

    if (shortcutKeyText.isNotEmpty())
    {
        g.setFont (mono (10.5f));
        g.setColour (textOff);
        g.drawText (shortcutKeyText, r.reduced (8, 0), juce::Justification::centredRight, true);
    }

    if (isTicked)
    {
        g.setColour (accent);
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f)
                           .withCentre ({ (float) r.getRight() - 12.0f,
                                          (float) r.getCentreY() }));
    }

    if (hasSubMenu)
    {
        juce::Path arrow;
        const float x = (float) r.getRight() - 12.0f;
        const float y = (float) r.getCentreY();
        arrow.startNewSubPath (x - 3.0f, y - 4.0f);
        arrow.lineTo (x + 1.0f, y);
        arrow.lineTo (x - 3.0f, y + 4.0f);
        g.setColour (textDim);
        g.strokePath (arrow, juce::PathStrokeType (1.3f));
    }

    juce::ignoreUnused (icon);
}

void AutomodLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y,
                                        int width, int height, bool isScrollbarVertical,
                                        int thumbStartPosition, int thumbSize,
                                        bool isMouseOver, bool isMouseDown)
{
    g.setColour (inset);
    g.fillRoundedRectangle (juce::Rectangle<int> (x, y, width, height).toFloat(), 3.0f);

    if (thumbSize <= 0)
        return;

    auto thumb = isScrollbarVertical
                     ? juce::Rectangle<int> (x + 2, thumbStartPosition, width - 4, thumbSize)
                     : juce::Rectangle<int> (thumbStartPosition, y + 2, thumbSize, height - 4);

    g.setColour (isMouseDown ? accent : (isMouseOver ? lineStrong : line));
    g.fillRoundedRectangle (thumb.toFloat(), 3.0f);
}

juce::Font AutomodLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return font (juce::jlimit (9.0f, 12.5f, (float) buttonHeight * 0.32f), true);
}

juce::Font AutomodLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return font (12.0f);
}

juce::Font AutomodLookAndFeel::getPopupMenuFont()
{
    return font (12.0f);
}

} // namespace acna::automod::theme



