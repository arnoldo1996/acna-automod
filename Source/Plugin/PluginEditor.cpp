#include "Plugin/PluginEditor.h"
#include "Plugin/PluginProcessor.h"
#include "Core/ParamIDs.h"
#include "AcnaBrand.h"
#include <algorithm>
#include <cmath>

namespace acna::automod
{

//==============================================================================
class ChainSlotRow final : public juce::Component
{
public:
    ChainSlotRow (AutomodProcessor& processor, int index)
        : proc (processor),
          slot (index),
          gain (processor.apvts, param::slotId (param::sGain, index), "Gain",
                theme::laneColour (index + 2), " dB", 1)
    {
        ui::stylePowerButton (enable, theme::laneColour (index + 2));
        enable.setButtonText ("ON");
        addAndMakeVisible (enable);

        name.setFont (theme::font (13.0f, true));
        name.setColour (juce::Label::textColourId, theme::text);
        name.setJustificationType (juce::Justification::centredLeft);
        name.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (name);

        subtitle.setFont (theme::mono (9.5f));
        subtitle.setColour (juce::Label::textColourId, theme::textDim);
        subtitle.setJustificationType (juce::Justification::centredLeft);
        subtitle.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (subtitle);

        addAndMakeVisible (gain);

        ui::styleActionButton (loadButton, theme::accent);
        loadButton.setButtonText ("LOAD");
        loadButton.onClick = [this] { if (onLoad) onLoad (slot); };
        addAndMakeVisible (loadButton);

        ui::styleActionButton (editButton, theme::accent2);
        editButton.setButtonText ("EDIT");
        editButton.onClick = [this] { if (onEdit) onEdit (slot); };
        addAndMakeVisible (editButton);

        ui::styleActionButton (removeButton, theme::danger);
        removeButton.setButtonText ("X");
        removeButton.onClick = [this] { if (onRemove) onRemove (slot); };
        addAndMakeVisible (removeButton);

        enableAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            processor.apvts, param::slotId (param::sEnabled, index), enable);
    }

    void refresh()
    {
        const bool loaded = proc.host.isSlotLoaded (slot);
        const auto slotName = proc.host.getSlotName (slot);
        const auto maker = proc.host.getSlotManufacturer (slot);
        const auto error = proc.host.getSlotError (slot);
        const int params = proc.host.getSlotParamCount (slot);

        if (slotName.isEmpty())
        {
            name.setText ("Empty slot", juce::dontSendNotification);
            subtitle.setText ("Press LOAD to host a VST3", juce::dontSendNotification);
            subtitle.setColour (juce::Label::textColourId, theme::textOff);
        }
        else
        {
            name.setText (slotName, juce::dontSendNotification);

            if (error.isNotEmpty())
            {
                subtitle.setText ("ERROR: " + error, juce::dontSendNotification);
                subtitle.setColour (juce::Label::textColourId, theme::danger);
            }
            else
            {
                subtitle.setText ((maker.isNotEmpty() ? maker + "  |  " : juce::String())
                                      + juce::String (params) + " params",
                                  juce::dontSendNotification);
                subtitle.setColour (juce::Label::textColourId, theme::textDim);
            }
        }

        editButton.setEnabled (loaded);
        removeButton.setEnabled (loaded);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        theme::drawPlate (g, b, theme::panel, theme::line, 6.0f);

        const bool loaded = proc.host.isSlotLoaded (slot);

        g.setColour (theme::laneColour (slot + 2).withAlpha (loaded ? 1.0f : 0.35f));
        g.fillRect (juce::Rectangle<float> (b.getX() + 3.0f, b.getY() + 6.0f,
                                            2.0f, b.getHeight() - 12.0f));

        g.setFont (theme::titleFont (12.0f));
        g.setColour (loaded ? theme::laneColour (slot + 2) : theme::textOff);
        g.drawText (juce::String (slot + 1).paddedLeft ('0', 2),
                    juce::Rectangle<float> (b.getX() + 8.0f, b.getY() + 6.0f, 26.0f, 16.0f).toNearestInt(),
                    juce::Justification::centredLeft, false);

        g.setColour (loaded ? theme::ok : theme::textOff);
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f)
                           .withCentre ({ b.getRight() - 10.0f, b.getY() + 10.0f }));
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (6, 4);

        auto bottom = b.removeFromBottom (22);
        auto top = b;

        enable.setBounds (top.removeFromLeft (28).withSizeKeepingCentre (28, 22));
        top.removeFromLeft (6);
        top.removeFromLeft (26);   // painted index

        gain.setBounds (top.removeFromRight (48));
        top.removeFromRight (4);

        name.setBounds (top.removeFromTop (juce::jmax (16, top.getHeight() / 2)));
        subtitle.setBounds (top);

        removeButton.setBounds (bottom.removeFromRight (24));
        bottom.removeFromRight (4);
        editButton.setBounds (bottom.removeFromRight (46));
        bottom.removeFromRight (4);
        loadButton.setBounds (bottom.removeFromRight (54));
    }

    std::function<void (int)> onLoad;
    std::function<void (int)> onEdit;
    std::function<void (int)> onRemove;

private:
    AutomodProcessor& proc;
    const int slot;

    juce::TextButton enable { "ON" };
    juce::Label      name;
    juce::Label      subtitle;
    Knob             gain;

    juce::TextButton loadButton   { "LOAD" };
    juce::TextButton editButton   { "EDIT" };
    juce::TextButton removeButton { "X" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttachment;

    JUCE_DECLARE_NON_COPYABLE (ChainSlotRow)
};

//==============================================================================
AutomodEditor::AutomodEditor (AutomodProcessor& processor)
    : AudioProcessorEditor (&processor),
      proc (processor),
      scope (processor),
      amountKnob (processor.apvts, param::gAmount, "Amount", theme::accent, "%", 0),
      rateKnob (processor.apvts, param::gRate, "Rate", theme::accent, "x", 2),
      globalSmoothKnob (processor.apvts, param::gSmooth, "Smooth", theme::accent, " ms", 0),
      inputKnob (processor.apvts, param::gInput, "Input", theme::accent2, " dB", 1),
      outputKnob (processor.apvts, param::gOutput, "Output", theme::accent2, " dB", 1),
      bpmBox (processor.apvts, param::gBpm, "BPM", theme::amber, "", 1),
      seedBoxGlobal (processor.apvts, param::gSeed, "Seed", theme::amber, "", 0),
      meter (processor),
      browser (processor)
{
    setLookAndFeel (&lnf);
    setOpaque (true);
    setResizable (true, true);
    setResizeLimits (1120, 800, 1800, 1200);
    setSize (1200, 880);

    // ---- top bar ----------------------------------------------------------
    presetCombo.setJustificationType (juce::Justification::centredLeft);
    presetCombo.setTooltip ("Factory motions and user presets");
    presetCombo.onChange = [this]
    {
        if (suppressPresetChange)
            return;

        const int id = presetCombo.getSelectedId();

        if (id == 1 || id <= 0)
            return;

        if (id >= 2 && id <= 1 + proc.getNumFactoryMotions())
        {
            proc.loadFactoryMotion (id - 2);
            selectLane (selectedLane);
        }
        else if (id >= 101)
        {
            loadUserPreset (id - 101);
        }

        refreshStatus();
    };
    addAndMakeVisible (presetCombo);

    ui::styleActionButton (saveButton, theme::accent);
    saveButton.onClick = [this] { savePresetDialog(); };
    saveButton.setTooltip ("Save the complete state, including the hosted chain");
    addAndMakeVisible (saveButton);

    ui::styleActionButton (randomButton, theme::accent2);
    randomButton.onClick = [this]
    {
        proc.randomiseAll (false);
        suppressPresetChange = true;
        presetCombo.setSelectedId (1, juce::dontSendNotification);
        suppressPresetChange = false;
        selectLane (selectedLane);
    };
    randomButton.setTooltip ("Fresh generator, seed, rate, depth and phase on every lane");
    addAndMakeVisible (randomButton);

    ui::styleActionButton (mutateButton, theme::amber);
    mutateButton.onClick = [this]
    {
        proc.mutate();
        suppressPresetChange = true;
        presetCombo.setSelectedId (1, juce::dontSendNotification);
        suppressPresetChange = false;
        selectLane (selectedLane);
    };
    mutateButton.setTooltip ("Nudge every lane without losing the current shape");
    addAndMakeVisible (mutateButton);

    ui::styleActionButton (prismButton, theme::laneColour (3));
    prismButton.onClick = [this]
    {
        proc.prism();
        suppressPresetChange = true;
        presetCombo.setSelectedId (1, juce::dontSendNotification);
        suppressPresetChange = false;
        selectLane (selectedLane);
    };
    prismButton.setTooltip ("Grow mirrored siblings across every lane from lane 1");
    addAndMakeVisible (prismButton);

    ui::styleActionButton (scatterButton, theme::accent);
    scatterButton.onClick = [this] { proc.scatterRoutes(); };
    scatterButton.setTooltip ("Assign the loaded plug-in parameters to lanes at random");
    addAndMakeVisible (scatterButton);

    const char* genNames[] = { "CHAOS", "NEURO", "REFLECT", "S & H" };

    for (int i = 0; i < 4; ++i)
    {
        ui::styleActionButton (genButtons[(size_t) i], theme::laneColour (i));
        genButtons[(size_t) i].setButtonText (genNames[i]);
        genButtons[(size_t) i].onClick = [this, i]
        {
            proc.setPlainValue (param::gGenPreset, (float) i);
            proc.applyGenerator (i);
            suppressPresetChange = true;
            presetCombo.setSelectedId (1, juce::dontSendNotification);
            suppressPresetChange = false;
            selectLane (selectedLane);
        };
        addAndMakeVisible (genButtons[(size_t) i]);
    }

    addAndMakeVisible (scope);

    // ---- inspector --------------------------------------------------------
    inspectorLaneLabel.setFont (theme::titleFont (12.0f));
    inspectorLaneLabel.setColour (juce::Label::textColourId, theme::accent);
    inspectorLaneLabel.setJustificationType (juce::Justification::centredLeft);
    inspectorLaneLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (inspectorLaneLabel);

    ui::styleActionButton (destButton, theme::accent);
    destButton.onClick = [this] { showDestinationMenu (inspectorLane); };
    destButton.setTooltip ("Choose the hosted parameter this lane rides");
    addAndMakeVisible (destButton);

    ui::styleActionButton (capButton, theme::amber);
    capButton.onClick = [this] { proc.captureLaneBase (inspectorLane); };
    capButton.setTooltip ("Capture the plug-in's current value as this lane's base");
    addAndMakeVisible (capButton);

    // ---- global -----------------------------------------------------------
    addAndMakeVisible (amountKnob);
    addAndMakeVisible (rateKnob);
    addAndMakeVisible (globalSmoothKnob);
    addAndMakeVisible (inputKnob);
    addAndMakeVisible (outputKnob);
    addAndMakeVisible (bpmBox);
    addAndMakeVisible (seedBoxGlobal);

    ui::stylePowerButton (bypassButton, theme::danger);
    bypassButton.setButtonText ("BYPASS");
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, param::gBypass, bypassButton);

    ui::stylePowerButton (syncButton, theme::accent);
    syncButton.setButtonText ("SYNC");
    addAndMakeVisible (syncButton);
    syncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, param::gTempoSync, syncButton);

    addAndMakeVisible (meter);

    // ---- chain rows -------------------------------------------------------
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto row = std::make_unique<ChainSlotRow> (proc, s);
        row->onLoad   = [this] (int slot) { openBrowser (slot); };
        row->onEdit   = [this] (int slot) { openHostEditor (slot); };
        row->onRemove = [this] (int slot) { unloadSlot (slot); };
        addAndMakeVisible (*row);
        slotRows[(size_t) s] = std::move (row);
    }

    // ---- lane strips ------------------------------------------------------
    for (int l = 0; l < kNumLanes; ++l)
    {
        auto strip = std::make_unique<LaneStrip> (proc, l);
        strip->onSelected = [this] (int lane) { selectLane (lane); };
        strip->onDestinationClicked = [this] (int lane)
        {
            selectLane (lane);
            showDestinationMenu (lane);
        };
        addAndMakeVisible (*strip);
        strips[(size_t) l] = std::move (strip);
    }

    // ---- status / browser -------------------------------------------------
    statusLabel.setFont (theme::mono (10.0f));
    statusLabel.setColour (juce::Label::textColourId, theme::textDim);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (statusLabel);

    addChildComponent (browser);

    selectLane (0);
    rebuildPresetList (1);
    refreshStatus();
    resized();

    startTimerHz (30);
}

AutomodEditor::~AutomodEditor()
{
    stopTimer();

    for (auto& w : hostWindows)
        w.reset();

    proc.host.purgeRetired();

    setLookAndFeel (nullptr);
}

//==============================================================================
void AutomodEditor::prepareSnapshot()
{
    slowTick = 0;
    timerCallback();
    resized();
}

//==============================================================================
juce::Rectangle<int> AutomodEditor::panelContent (juce::Rectangle<int> panel) const
{
    return panel.reduced (8, 5).withTrimmedTop (20);
}

//==============================================================================
void AutomodEditor::selectLane (int lane)
{
    selectedLane = juce::jlimit (0, kNumLanes - 1, lane);
    proc.shared.selectedLane.store (selectedLane);

    for (auto& s : strips)
        s->setSelected (s->getLane() == selectedLane);

    scope.setSelectedLane (selectedLane);
    bindInspector (selectedLane);
    repaint();
}

void AutomodEditor::bindInspector (int lane)
{
    lane = juce::jlimit (0, kNumLanes - 1, lane);

    const auto colour = theme::laneColour (lane);
    const int gen = juce::jlimit (0, kNumGenerators - 1,
                                  (int) *proc.ph.lane[(size_t) lane].gen());
    const auto genName = juce::StringArray::fromTokens (kGeneratorNames, ",", "")
                             [juce::jlimit (0, kNumGenerators - 1, gen)];

    inspectorLaneLabel.setText ("LANE " + juce::String (lane + 1) + "  /  " + genName.toUpperCase(),
                                juce::dontSendNotification);

    if (lane == inspectorLane && genCombo != nullptr)
        return;

    inspectorLane = lane;

    genCombo  = std::make_unique<LabeledCombo> (proc.apvts, param::laneId (param::lGen, lane),
                                                "Generator", colour);
    rateCombo = std::make_unique<LabeledCombo> (proc.apvts, param::laneId (param::lRate, lane),
                                                "Rate", colour);
    polCombo  = std::make_unique<LabeledCombo> (proc.apvts, param::laneId (param::lPolarity, lane),
                                                "Polarity", colour);

    baseKnob   = std::make_unique<Knob> (proc.apvts, param::laneId (param::lBase, lane),
                                         "Base", colour, "", 2);
    depthKnob  = std::make_unique<Knob> (proc.apvts, param::laneId (param::lDepth, lane),
                                         "Depth", colour, "%", 0);
    phaseKnob  = std::make_unique<Knob> (proc.apvts, param::laneId (param::lPhase, lane),
                                         "Phase", colour, "", 2);
    smoothKnob = std::make_unique<Knob> (proc.apvts, param::laneId (param::lSmooth, lane),
                                         "Smooth", colour, " ms", 0);
    seedBox    = std::make_unique<ValueBox> (proc.apvts, param::laneId (param::lSeed, lane),
                                             "Seed", colour, "", 0);

    addAndMakeVisible (*genCombo);
    addAndMakeVisible (*rateCombo);
    addAndMakeVisible (*polCombo);
    addAndMakeVisible (*baseKnob);
    addAndMakeVisible (*depthKnob);
    addAndMakeVisible (*phaseKnob);
    addAndMakeVisible (*smoothKnob);
    addAndMakeVisible (*seedBox);

    layoutInspector();
}

void AutomodEditor::layoutInspector()
{
    if (genCombo == nullptr || baseKnob == nullptr)
        return;

    auto content = panelContent (inspectorBounds);

    if (content.getHeight() <= 20)
        return;

    auto row1 = content.removeFromTop (36);
    content.removeFromTop (4);
    auto row2 = content;

    const int gap = 6;

    inspectorLaneLabel.setBounds (row1.removeFromLeft (72));
    row1.removeFromLeft (gap);
    genCombo->setBounds (row1.removeFromLeft (104));
    row1.removeFromLeft (gap);
    rateCombo->setBounds (row1.removeFromLeft (82));
    row1.removeFromLeft (gap);
    polCombo->setBounds (row1.removeFromLeft (84));
    row1.removeFromLeft (gap);
    capButton.setBounds (row1.removeFromRight (42));
    row1.removeFromRight (gap);
    destButton.setBounds (row1);

    baseKnob->setBounds (row2.removeFromLeft (54));
    row2.removeFromLeft (gap);
    depthKnob->setBounds (row2.removeFromLeft (54));
    row2.removeFromLeft (gap);
    phaseKnob->setBounds (row2.removeFromLeft (54));
    row2.removeFromLeft (gap);
    smoothKnob->setBounds (row2.removeFromLeft (54));
    row2.removeFromLeft (gap + 4);
    seedBox->setBounds (row2.removeFromLeft (82));
}

//==============================================================================
void AutomodEditor::showDestinationMenu (int lane)
{
    if (lane < 0 || lane >= kNumLanes)
        return;

    juce::PopupMenu menu;

    for (int s = 0; s < kNumSlots; ++s)
    {
        juce::StringArray names;
        proc.host.getSlotParameterNames (s, names);

        if (names.isEmpty())
            continue;

        juce::PopupMenu sub;
        const int limit = juce::jmin (names.size(), 512);

        for (int p = 0; p < limit; ++p)
            sub.addItem (s * 10000 + p + 1, names[p]);

        if (names.size() > limit)
        {
            sub.addSeparator();
            sub.addItem (-2, "... " + juce::String (names.size() - limit) + " more (use Scatter)",
                         false, false);
        }

        auto slotName = proc.host.getSlotName (s);
        if (slotName.isEmpty())
            slotName = "Slot " + juce::String (s + 1);

        menu.addSubMenu ("Slot " + juce::String (s + 1) + "  |  " + slotName, sub);
    }

    if (menu.getNumItems() == 0)
        menu.addItem (-2, "No plug-ins loaded", false, false);

    menu.addSeparator();
    menu.addItem (999999, "Unmap this lane");

    auto* target = strips[(size_t) lane].get();

    menu.showMenuAsync (juce::PopupMenu::Options()
                            .withTargetComponent (target)
                            .withMinimumWidth (260),
                        [this, lane] (int result)
                        {
                            if (result == 999999)
                                proc.setLaneDestination (lane, 0, -1, false);
                            else if (result > 0 && result != -2)
                            {
                                const int slot  = (result - 1) / 10000;
                                const int param = (result - 1) % 10000;
                                proc.setLaneDestination (lane, slot, param, true);
                            }

                            if (lane == inspectorLane)
                                destButton.setButtonText (proc.getLaneDestinationText (lane));
                        });
}

//==============================================================================
void AutomodEditor::openBrowser (int slot)
{
    browser.onChoose = [this, slot] (const juce::PluginDescription& desc)
    {
        juce::String error;

        if (! proc.loadPluginIntoSlot (slot, desc, error))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                    "Could not load plug-in", error);
        }

        if (slotRows[(size_t) slot] != nullptr)
            slotRows[(size_t) slot]->refresh();

        refreshStatus();
    };

    browser.showForSlot (slot);
}

void AutomodEditor::openHostEditor (int slot)
{
    auto* instance = proc.host.getInstance (slot);

    if (instance == nullptr)
        return;

    if (hostWindows[(size_t) slot] != nullptr)
    {
        if (&hostWindows[(size_t) slot]->getInstance() == instance)
        {
            hostWindows[(size_t) slot]->setVisible (true);
            hostWindows[(size_t) slot]->toFront (true);
            return;
        }

        hostWindows[(size_t) slot].reset();
    }

    hostWindows[(size_t) slot] = std::make_unique<HostWindow> (
        *instance, proc.host.getSlotName (slot).isNotEmpty()
                       ? proc.host.getSlotName (slot)
                       : "Slot " + juce::String (slot + 1));
}

void AutomodEditor::unloadSlot (int slot)
{
    if (slot < 0 || slot >= kNumSlots)
        return;

    hostWindows[(size_t) slot].reset();
    proc.unloadSlot (slot);
    proc.host.purgeRetired();

    if (slotRows[(size_t) slot] != nullptr)
        slotRows[(size_t) slot]->refresh();

    refreshStatus();
}

//==============================================================================
void AutomodEditor::rebuildPresetList (int selectId)
{
    suppressPresetChange = true;

    presetCombo.clear (juce::dontSendNotification);
    presetCombo.addItem ("Custom motion", 1);

    for (int i = 0; i < proc.getNumFactoryMotions(); ++i)
        presetCombo.addItem ("F  |  " + proc.getFactoryMotionName (i), i + 2);

    userPresets = proc.presets.listUserPresets();

    for (int i = 0; i < userPresets.size(); ++i)
        presetCombo.addItem ("U  |  " + userPresets[i], 101 + i);

    if (selectId > 0)
        presetCombo.setSelectedId (selectId, juce::dontSendNotification);
    else if (presetCombo.getNumItems() > 0)
        presetCombo.setSelectedId (1, juce::dontSendNotification);

    suppressPresetChange = false;
}

void AutomodEditor::savePresetDialog()
{
    auto* window = new juce::AlertWindow ("Save Preset",
                                          "Name this motion. The hosted chain is saved too.",
                                          juce::MessageBoxIconType::NoIcon);

    const auto suggested = "Motion " + juce::String (proc.presets.listUserPresets().size() + 1);
    window->addTextEditor ("name", suggested);
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    window->enterModalState (true,
                             juce::ModalCallbackFunction::create ([this, window] (int result)
                             {
                                 const auto name = window->getTextEditorContents ("name");
                                 delete window;

                                 if (result != 1)
                                     return;

                                 juce::String error;

                                 if (! proc.presets.saveUserPreset (name, error))
                                 {
                                     juce::AlertWindow::showMessageBoxAsync (
                                         juce::MessageBoxIconType::WarningIcon,
                                         "Could not save preset", error);
                                     return;
                                 }

                                 const auto clean = PresetManager::sanitiseName (name);
                                 userPresets = proc.presets.listUserPresets();
                                 rebuildPresetList (101 + juce::jmax (0, userPresets.indexOf (clean)));
                             }),
                             false);
}

void AutomodEditor::loadUserPreset (int userIndex)
{
    if (userIndex < 0 || userIndex >= userPresets.size())
        return;

    const auto file = PresetManager::fileForName (userPresets[userIndex]);
    juce::String error;

    if (! proc.presets.loadUserPreset (file, error))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                "Could not load preset", error);
    }

    selectLane (selectedLane);
}

//==============================================================================
void AutomodEditor::refreshStatus()
{
    juce::String text;

    if (proc.host.isScanning())
    {
        const auto current = proc.host.currentScanName();
        text = "SCANNING  |  " + (current.isNotEmpty() ? current : juce::String ("..."))
             + "  " + juce::String (juce::roundToInt (proc.host.scanProgress() * 100.0f)) + "%";
    }
    else
    {
        int loaded = 0;

        for (int s = 0; s < kNumSlots; ++s)
            if (proc.host.isSlotLoaded (s))
                ++loaded;

        if (loaded == 0)
            text = "NO HOSTED PLUG-IN  |  PRESS LOAD IN A SLOT TO BEGIN";
        else
            text = juce::String (loaded) + " HOSTED  |  LATENCY "
                 + juce::String (proc.host.getChainLatencySamples()) + " SMP  |  SEED "
                 + juce::String (juce::roundToInt (proc.getPlainValue (param::gSeed)));

        if (proc.host.hasKnownPlugins() == false)
            text = "VST3 BROWSER EMPTY  |  OPEN LOAD IN A SLOT, THEN PRESS RESCAN";
    }

    statusLabel.setText (text, juce::dontSendNotification);
}

//==============================================================================
void AutomodEditor::timerCallback()
{
    scope.refresh();
    meter.refresh();

    for (auto& s : strips)
        s->refresh();

    const bool slow = (slowTick++ % 8) == 0;

    if (slow)
    {
        for (auto& r : slotRows)
            r->refresh();

        const auto destText = (inspectorLane >= 0)
                                  ? proc.getLaneDestinationText (inspectorLane)
                                  : juce::String();
        if (destButton.getButtonText() != destText)
            destButton.setButtonText (destText);

        refreshStatus();
    }

    if (inspectorLane >= 0)
    {
        const int gen = juce::jlimit (0, kNumGenerators - 1,
                                      (int) *proc.ph.lane[(size_t) inspectorLane].gen());
        const auto genName = juce::StringArray::fromTokens (kGeneratorNames, ",", "")
                                 [juce::jlimit (0, kNumGenerators - 1, gen)];
        const auto title = "LANE " + juce::String (inspectorLane + 1)
                         + "  /  " + genName.toUpperCase();

        if (inspectorLaneLabel.getText() != title)
            inspectorLaneLabel.setText (title, juce::dontSendNotification);
    }

    for (int s = 0; s < kNumSlots; ++s)
    {
        if (hostWindows[(size_t) s] != nullptr)
        {
            auto* instance = proc.host.getInstance (s);

            if (instance != &hostWindows[(size_t) s]->getInstance())
                hostWindows[(size_t) s].reset();
        }
    }

    proc.host.purgeRetired();
    proc.bank.pump();
}

//==============================================================================
bool AutomodEditor::keyPressed (const juce::KeyPress& key)
{
    if (acna::brandtheme::handleThemeKey (key))
    {
        theme::refreshBrandPalette();
        lnf.refreshColours();
        sendLookAndFeelChange();
        repaint();
        return true;
    }
    return false;
}

void AutomodEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient gradient (theme::bg.brighter (0.035f), 0.0f, 0.0f,
                                   theme::bg, 0.0f, (float) getHeight(), false);
    g.setGradientFill (gradient);
    g.fillRect (getLocalBounds());

    // top bar
    theme::drawPlate (g, topBarBounds.toFloat(), theme::panel, theme::line, 8.0f);

    g.setColour (theme::accent.withAlpha (0.55f));
    g.fillRect (topBarBounds.getX() + 10.0f, topBarBounds.getBottom() - 1.0f,
                topBarBounds.getWidth() - 20.0f, 1.0f);

    // wordmark
    auto logo = topBarBounds.reduced (12, 0).removeFromLeft (190);
    const auto lx = logo.getX();
    const auto ly = logo.getY();

    acna::brand::drawMark (g, juce::Rectangle<int> (lx, ly + 4, 16, 16).toFloat(),
                           theme::text, theme::accent);

    g.setFont (theme::mono (7.0f));
    g.setColour (theme::textDim);
    g.drawText ("ACNA AUDIO", juce::Rectangle<int> (lx + 22, ly + 1, logo.getWidth() - 22, 9),
                juce::Justification::centredLeft, false);

    g.setFont (theme::titleFont (21.0f));
    g.setColour (theme::accent);
    g.drawText ("AUTOMOD", juce::Rectangle<int> (lx + 22, ly + 12, logo.getWidth() - 22, 24),
                juce::Justification::centredLeft, true);

    g.setFont (theme::mono (8.0f));
    g.setColour (theme::textOff);
    g.drawText ("GENERATIVE AUTOMATION HOST",
                juce::Rectangle<int> (lx, ly + 38, logo.getWidth(), 11),
                juce::Justification::centredLeft, true);

    // section panels
    theme::drawPanel (g, inspectorBounds.toFloat(), "LANE INSPECTOR", theme::accent);
    theme::drawPanel (g, globalBounds.toFloat(), "GLOBAL", theme::amber);
    theme::drawPanel (g, chainBounds.toFloat(), "VST3 CHAIN", theme::accent2);

    g.setColour (theme::line.withAlpha (0.6f));
    g.fillRect (statusBounds.getX(), statusBounds.getY() - 2,
                statusBounds.getWidth(), 1);
}

//==============================================================================
void AutomodEditor::resized()
{
    auto outer = getLocalBounds().reduced (10);

    topBarBounds = outer.removeFromTop (52);
    outer.removeFromTop (8);
    statusBounds = outer.removeFromBottom (16);
    outer.removeFromBottom (6);

    auto right = outer.removeFromRight (334);
    outer.removeFromRight (10);
    auto left = outer;

    scopeBounds = left.removeFromTop (140);
    left.removeFromTop (8);

    inspectorBounds = left.removeFromTop (126);
    left.removeFromTop (8);

    laneDeckBounds = left;

    globalBounds = right.removeFromTop (214);
    right.removeFromTop (8);
    chainBounds = right;

    // ---- top bar ----------------------------------------------------------
    {
        auto b = topBarBounds.reduced (10, 9);
        b.removeFromLeft (190);

        presetCombo.setBounds (b.removeFromLeft (166).withSizeKeepingCentre (166, 26));
        b.removeFromLeft (6);
        saveButton.setBounds (b.removeFromLeft (52).withSizeKeepingCentre (52, 26));
        b.removeFromLeft (8);
        randomButton.setBounds (b.removeFromLeft (102).withSizeKeepingCentre (102, 30));
        b.removeFromLeft (5);
        mutateButton.setBounds (b.removeFromLeft (64).withSizeKeepingCentre (64, 28));
        b.removeFromLeft (5);
        prismButton.setBounds (b.removeFromLeft (56).withSizeKeepingCentre (56, 28));
        b.removeFromLeft (5);
        scatterButton.setBounds (b.removeFromLeft (76).withSizeKeepingCentre (76, 28));
        b.removeFromLeft (8);

        for (auto& gb : genButtons)
        {
            gb.setBounds (b.removeFromLeft (54).withSizeKeepingCentre (54, 28));
            b.removeFromLeft (4);
        }

        meter.setBounds (b.removeFromRight (62).withSizeKeepingCentre (62, 22));
    }

    // ---- scope ------------------------------------------------------------
    scope.setBounds (scopeBounds);

    // ---- inspector --------------------------------------------------------
    layoutInspector();

    // ---- lane deck --------------------------------------------------------
    if (strips[0] != nullptr)
    {
        const int gap = 5;
        const int rowH = juce::jmax (34, (laneDeckBounds.getHeight() - gap * (kNumLanes - 1)) / kNumLanes);

        for (int l = 0; l < kNumLanes; ++l)
            strips[(size_t) l]->setBounds (laneDeckBounds.getX(),
                                           laneDeckBounds.getY() + l * (rowH + gap),
                                           laneDeckBounds.getWidth(), rowH);
    }

    // ---- global -----------------------------------------------------------
    {
        auto content = panelContent (globalBounds);

        auto row1 = content.removeFromTop (66);
        content.removeFromTop (4);
        auto row2 = content.removeFromTop (58);
        content.removeFromTop (4);
        auto row3 = content;

        const int w = juce::jmax (56, (row1.getWidth() - 12) / 3);

        amountKnob.setBounds (row1.removeFromLeft (w));
        row1.removeFromLeft (6);
        rateKnob.setBounds (row1.removeFromLeft (w));
        row1.removeFromLeft (6);
        globalSmoothKnob.setBounds (row1.removeFromLeft (w));

        inputKnob.setBounds (row2.removeFromLeft (60));
        row2.removeFromLeft (5);
        outputKnob.setBounds (row2.removeFromLeft (60));
        row2.removeFromLeft (5);

        const int boxW = juce::jmax (70, (row2.getWidth() - 6) / 2);
        bpmBox.setBounds (row2.removeFromLeft (boxW));
        row2.removeFromLeft (6);
        seedBoxGlobal.setBounds (row2);

        bypassButton.setBounds (row3.removeFromLeft (88).withSizeKeepingCentre (88, 24));
        row3.removeFromLeft (6);
        syncButton.setBounds (row3.removeFromLeft (70).withSizeKeepingCentre (70, 24));
        row3.removeFromLeft (6);
        meter.setBounds (row3.withSizeKeepingCentre (juce::jmax (20, row3.getWidth()), 14));
    }

    // ---- chain ------------------------------------------------------------
    if (slotRows[0] != nullptr)
    {
        auto content = panelContent (chainBounds);
        const int gap = 6;
        const int rowH = juce::jmax (72, (content.getHeight() - gap * (kNumSlots - 1)) / kNumSlots);

        for (int s = 0; s < kNumSlots; ++s)
            slotRows[(size_t) s]->setBounds (content.getX(),
                                             content.getY() + s * (rowH + gap),
                                             content.getWidth(), rowH);
    }

    // ---- status / browser -------------------------------------------------
    statusLabel.setBounds (statusBounds);
    browser.setBounds (getLocalBounds());
}

} // namespace acna::automod




