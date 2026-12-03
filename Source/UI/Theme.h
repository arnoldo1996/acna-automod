#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AcnaBrandTheme.h"

namespace acna::automod::theme
{

//==============================================================================
// AUTOMOD "Signal Console" palette on Brand System V1: obsidian and carbon
// surfaces, copper parent accent and the teal-slate product secondary.
//==============================================================================
inline  juce::Colour bg         { 0xff070b12 };
inline  juce::Colour panel      { 0xff0d1420 };
inline  juce::Colour panelAlt   { 0xff121b2b };
inline  juce::Colour inset      { 0xff050810 };
inline  juce::Colour line       { 0xff22304a };
inline  juce::Colour lineStrong { 0xff35496d };
inline  juce::Colour text       { 0xffe7eefc };
inline  juce::Colour textDim    { 0xff8b9ab8 };
inline  juce::Colour textOff    { 0xff4d5d78 };
inline  juce::Colour ink        { 0xff04070d };

inline juce::Colour accent     { 0xffa3501e };   // copper
inline juce::Colour accentDim  { 0xff6e3614 };
inline juce::Colour accentSoft { 0xffd07a45 };
inline juce::Colour accent2    { 0xff4a7d8a };   // product secondary
inline juce::Colour amber      { 0xffd9a441 };
inline juce::Colour ok         { 0xff6faf7a };
inline juce::Colour danger     { 0xffb4453b };

inline juce::Colour laneColours[] = {
    juce::Colour (0xffa3501e), juce::Colour (0xff4a7d8a),
    juce::Colour (0xffd9a441), juce::Colour (0xff3c5a9a),
    juce::Colour (0xff6faf7a), juce::Colour (0xffc98a2e),
    juce::Colour (0xff8e2f3c), juce::Colour (0xff6f8f7a)
};

inline juce::Colour laneColour (int lane)
{
    return laneColours[(size_t) (lane & 7)];
}

//==============================================================================
inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Bahnschrift", size,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font titleFont (float size)
{
    auto f = font (size, true);
    f.setExtraKerningFactor (0.16f);
    return f;
}

inline juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions ("Consolas", size, juce::Font::plain));
}

//==============================================================================
void drawPlate (juce::Graphics&, juce::Rectangle<float> bounds,
                juce::Colour fill, juce::Colour outline, float cut = 8.0f);

void drawPanel (juce::Graphics&, juce::Rectangle<float> bounds,
                const juce::String& title = {}, juce::Colour edge = juce::Colour());

void drawChip (juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& label,
               juce::Colour colour, bool filled = false);

//==============================================================================
class AutomodLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    AutomodLookAndFeel();

    /** Re-apply the mutable Brand System palette after a mode change. */
    void refreshColours();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& background,
                               bool highlighted, bool down) override;

    void drawButtonText (juce::Graphics&, juce::TextButton&,
                         bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;

    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;

    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height,
                        bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                        bool isMouseOver, bool isMouseDown) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};


inline void refreshBrandPalette()
{
    const auto& p = acna::brandtheme::palette();
    bg = p.background;
    panel = p.surface;
    panelAlt = p.surfaceAlt;
    inset = p.inset;
    line = p.border;
    lineStrong = p.borderStrong;
    text = p.text;
    textDim = p.textMuted;
    textOff = p.textFaint;
    ink = p.ink;
    accent = p.accent;
    accentDim = p.accentDim;
    accentSoft = p.accentSoft;
    accent2 = p.secondary;
    amber = p.warning;
    ok = p.success;
    danger = p.danger;
    laneColours[0] = p.accent;
    laneColours[1] = p.secondary;
    laneColours[2] = p.warning;
    laneColours[3] = p.success;
    laneColours[4] = p.accentSoft;
    laneColours[5] = p.secondarySoft;
    laneColours[6] = p.danger;
    laneColours[7] = p.textMuted;
}

inline struct BrandThemeInit
{
    BrandThemeInit()
    {
        acna::brandtheme::initProduct (acna::brandtheme::Product::Automod);
        refreshBrandPalette();
        acna::brandtheme::addListener ([] { refreshBrandPalette(); });
    }
} brandThemeInit;

/** Guarantees the palette is current before editor members are constructed. */
struct BrandPaletteBootstrap
{
    BrandPaletteBootstrap() { refreshBrandPalette(); }
};
} // namespace acna::automod::theme





