#include "UI/BrowserPanel.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"
#include "Plugin/PluginProcessor.h"
#include <algorithm>

namespace acna::automod
{

BrowserPanel::BrowserPanel (AutomodProcessor& processor) : proc (processor)
{
    setVisible (false);
    setAlwaysOnTop (true);

    title.setFont (theme::titleFont (13.0f));
    title.setColour (juce::Label::textColourId, theme::accent);
    title.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (title);

    ui::styleActionButton (closeButton, theme::danger);
    closeButton.onClick = [this] { hide(); };
    addAndMakeVisible (closeButton);

    search.setTextToShowWhenEmpty ("Search plug-ins...", theme::textOff);
    search.setFont (theme::font (12.0f));
    search.setColour (juce::TextEditor::backgroundColourId, theme::inset);
    search.setColour (juce::TextEditor::textColourId, theme::text);
    search.setColour (juce::TextEditor::outlineColourId, theme::line);
    search.setColour (juce::TextEditor::focusedOutlineColourId, theme::accentDim);
    search.setColour (juce::TextEditor::highlightColourId, theme::accent.withAlpha (0.25f));
    search.onTextChange = [this] { rebuildFiltered(); };
    addAndMakeVisible (search);

    ui::styleActionButton (scanButton, theme::amber);
    scanButton.onClick = [this] { proc.host.scanAsync(); };
    addAndMakeVisible (scanButton);

    list.setRowHeight (26);
    list.setMultipleSelectionEnabled (false);
    list.setOutlineThickness (1);
    list.setColour (juce::ListBox::backgroundColourId, theme::inset);
    list.setColour (juce::ListBox::outlineColourId, theme::line);
    list.setColour (juce::ListBox::textColourId, theme::text);
    list.setModel (this);
    addAndMakeVisible (list);

    ui::styleActionButton (loadButton, theme::accent);
    loadButton.setEnabled (false);
    loadButton.onClick = [this] { loadSelected(); };
    addAndMakeVisible (loadButton);

    status.setFont (theme::mono (10.0f));
    status.setColour (juce::Label::textColourId, theme::textDim);
    status.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (status);

    progress.setPercentageDisplay (false);
    progress.setColour (juce::ProgressBar::backgroundColourId, theme::inset);
    progress.setColour (juce::ProgressBar::foregroundColourId, theme::accent);
    addAndMakeVisible (progress);

    proc.host.addChangeListener (this);
}

BrowserPanel::~BrowserPanel()
{
    stopTimer();
    proc.host.removeChangeListener (this);
}

//==============================================================================
juce::Rectangle<int> BrowserPanel::panelArea() const
{
    const int w = juce::jlimit (420, juce::jmax (420, getWidth() - 80), 560);
    const int h = juce::jlimit (380, juce::jmax (380, getHeight() - 60), 560);
    return juce::Rectangle<int> (w, h).withCentre (getLocalBounds().getCentre());
}

void BrowserPanel::showForSlot (int slot)
{
    targetSlot = juce::jlimit (0, kNumSlots - 1, slot);
    title.setText ("VST3 BROWSER  /  LOAD INTO SLOT " + juce::String (targetSlot + 1),
                   juce::dontSendNotification);

    setVisible (true);
    toFront (true);
    refresh();
    startTimerHz (10);

    // First-run convenience: if the list has never been populated, start the
    // scan when the browser is opened rather than making the user find RESCAN.
    if (! proc.host.hasKnownPlugins() && ! proc.host.isScanning())
        proc.host.scanAsync();
}

void BrowserPanel::hide()
{
    stopTimer();
    setVisible (false);
}

//==============================================================================
void BrowserPanel::resized()
{
    auto p = panelArea().reduced (16);

    auto header = p.removeFromTop (28);
    closeButton.setBounds (header.removeFromRight (26));
    header.removeFromRight (8);
    title.setBounds (header);

    p.removeFromTop (8);

    auto searchRow = p.removeFromTop (28);
    scanButton.setBounds (searchRow.removeFromRight (70));
    searchRow.removeFromRight (8);
    search.setBounds (searchRow);

    p.removeFromTop (6);

    auto progressRow = p.removeFromTop (20);
    auto progressArea = progressRow.removeFromRight (170);
    progress.setBounds (progressArea.withSizeKeepingCentre (170, 10));
    status.setBounds (progressRow);

    p.removeFromTop (4);

    auto footer = p.removeFromBottom (30);
    loadButton.setBounds (footer.removeFromRight (110));
    footer.removeFromRight (10);

    p.removeFromBottom (6);
    list.setBounds (p);
}

void BrowserPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));

    auto p = panelArea().toFloat();
    theme::drawPlate (g, p, theme::panel, theme::lineStrong, 12.0f);

    g.setColour (theme::accent.withAlpha (0.7f));
    g.fillRect (p.getX() + 12.0f, p.getY() + 1.0f, p.getWidth() - 24.0f, 2.0f);

    g.setColour (theme::line);
    g.fillRect (p.getX() + 16.0f, p.getBottom() - 42.0f, p.getWidth() - 32.0f, 1.0f);
}

void BrowserPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! panelArea().contains (e.getPosition()))
        hide();
}

//==============================================================================
void BrowserPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void BrowserPanel::timerCallback()
{
    const bool scanning = proc.host.isScanning();
    const float p = proc.host.scanProgress();

    if (std::abs (p - (float) progressValue) > 0.001f)
    {
        progressValue = (double) p;
        progress.repaint();
    }

    const auto current = proc.host.currentScanName();
    const auto error = proc.host.scanError();

    if (scanning)
        status.setText ("Scanning " + (current.isNotEmpty() ? current : juce::String ("...")),
                        juce::dontSendNotification);
    else if (error.isNotEmpty())
        status.setText (error, juce::dontSendNotification);
    else
        status.setText (juce::String (filtered.size()) + " of "
                            + juce::String (allPlugins.size()) + " plug-ins",
                        juce::dontSendNotification);

    if (scanning != wasScanning)
    {
        wasScanning = scanning;
        refresh();
    }
}

void BrowserPanel::refresh()
{
    scanButton.setEnabled (! proc.host.isScanning());
    scanButton.setButtonText (proc.host.isScanning() ? "SCAN..." : "RESCAN");

    rebuildFiltered();
    repaint();
}

void BrowserPanel::rebuildFiltered()
{
    const int previousRow = list.getSelectedRow();
    juce::String previousName;

    if (previousRow >= 0 && previousRow < filtered.size())
        previousName = filtered[previousRow].name;

    allPlugins.clear();
    proc.host.getKnownPlugins (allPlugins);

    filtered.clear();

    const auto query = search.getText().trim().toLowerCase();

    for (const auto& d : allPlugins)
    {
        if (query.isEmpty()
            || d.name.toLowerCase().contains (query)
            || d.manufacturerName.toLowerCase().contains (query)
            || d.pluginFormatName.toLowerCase().contains (query))
            filtered.add (d);
    }

    std::sort (filtered.begin(), filtered.end(),
               [] (const juce::PluginDescription& a, const juce::PluginDescription& b)
               {
                   return a.name.compareIgnoreCase (b.name) < 0;
               });

    list.updateContent();

    int newRow = -1;
    if (previousName.isNotEmpty())
        for (int i = 0; i < filtered.size(); ++i)
            if (filtered[i].name == previousName)
            {
                newRow = i;
                break;
            }

    if (newRow >= 0)
        list.selectRow (newRow);

    loadButton.setEnabled (list.getSelectedRow() >= 0);
}

//==============================================================================
int BrowserPanel::getNumRows()
{
    return filtered.size();
}

void BrowserPanel::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= filtered.size())
        return;

    const auto& d = filtered[row];
    auto r = juce::Rectangle<int> (0, 0, width, height);

    g.setColour (selected ? theme::accent.withAlpha (0.16f)
                          : (row % 2 == 0 ? theme::panel : theme::panelAlt.withAlpha (0.45f)));
    g.fillRect (r);

    if (selected)
    {
        g.setColour (theme::accent);
        g.fillRect (r.getX(), r.getY() + 2, 2, r.getHeight() - 4);
    }

    g.setFont (theme::font (12.0f, selected));
    g.setColour (selected ? theme::text : theme::textDim);
    g.drawFittedText (d.name, r.reduced (9, 0).withTrimmedRight (110),
                      juce::Justification::centredLeft, 1, 0.9f);

    g.setFont (theme::mono (9.5f));
    g.setColour (theme::textOff);
    g.drawFittedText (d.manufacturerName, r.removeFromRight (110).reduced (0, 0),
                      juce::Justification::centredRight, 1, 0.9f);
}

void BrowserPanel::listBoxItemDoubleClicked (int, const juce::MouseEvent&)
{
    loadSelected();
}

void BrowserPanel::returnKeyPressed (int)
{
    loadSelected();
}

void BrowserPanel::loadSelected()
{
    const int row = list.getSelectedRow();

    if (row < 0 || row >= filtered.size())
        return;

    const auto desc = filtered[row];
    hide();

    if (onChoose)
        onChoose (desc);
}

} // namespace acna::automod
