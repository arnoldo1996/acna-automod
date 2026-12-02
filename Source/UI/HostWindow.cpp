#include "UI/HostWindow.h"
#include "UI/Theme.h"

namespace acna::automod
{

HostWindow::HostWindow (juce::AudioPluginInstance& instanceToHost, const juce::String& windowTitle)
    : juce::DocumentWindow (windowTitle, theme::panel, juce::DocumentWindow::closeButton),
      instance (instanceToHost)
{
    setUsingNativeTitleBar (true);
    setResizable (true, false);
    setResizeLimits (320, 200, 2400, 1600);

    if (auto* editor = instance.createEditorIfNeeded())
    {
        setContentOwned (editor, true);

        const int w = juce::jmax (360, editor->getWidth());
        const int h = juce::jmax (220, editor->getHeight());
        setSize (w, h);

        if (editor->isResizable())
            setResizable (true, false);
        else
            setResizable (false, false);
    }
    else
    {
        auto* label = new juce::Label ({}, "This plug-in does not provide an editor.");
        label->setFont (theme::font (13.0f));
        label->setColour (juce::Label::textColourId, theme::textDim);
        label->setJustificationType (juce::Justification::centred);
        label->setColour (juce::Label::backgroundColourId, theme::inset);
        setContentOwned (label, true);
        setSize (420, 120);
        setResizable (false, false);
    }

    centreWithSize (getWidth(), getHeight());
    setVisible (true);
}

HostWindow::~HostWindow()
{
    // ResizableWindow deletes owned content, which calls editorBeingDeleted on
    // the hosted instance. The instance itself is retired, not deleted here.
}

} // namespace acna::automod
