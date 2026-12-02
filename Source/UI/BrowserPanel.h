#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace acna::automod
{

class AutomodProcessor;

//==============================================================================
/** Full-editor overlay for choosing a VST3 to load into a chain slot. */
class BrowserPanel final : public juce::Component,
                           private juce::ChangeListener,
                           private juce::Timer,
                           private juce::ListBoxModel
{
public:
    explicit BrowserPanel (AutomodProcessor& processor);
    ~BrowserPanel() override;

    void showForSlot (int slot);
    void hide();

    std::function<void (const juce::PluginDescription&)> onChoose;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    // ListBoxModel
    int  getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void refresh();
    void rebuildFiltered();
    void loadSelected();

    juce::Rectangle<int> panelArea() const;

    AutomodProcessor& proc;
    int targetSlot = 0;

    juce::TextButton closeButton { "X" };
    juce::Label      title;
    juce::TextEditor search;
    juce::TextButton scanButton { "SCAN" };

    juce::ListBox list { "plugins", this };
    juce::TextButton loadButton { "LOAD" };

    juce::Label      status;

    double progressValue = 0.0;
    juce::ProgressBar progress { progressValue };

    juce::Array<juce::PluginDescription> allPlugins;
    juce::Array<juce::PluginDescription> filtered;

    bool wasScanning = false;

    JUCE_DECLARE_NON_COPYABLE (BrowserPanel)
};

} // namespace acna::automod
