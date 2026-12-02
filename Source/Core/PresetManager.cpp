#include "Core/PresetManager.h"
#include "Plugin/PluginProcessor.h"
#include "AcnaUserPaths.h"

namespace acna::automod
{

PresetManager::PresetManager (AutomodProcessor& processor) : owner (processor) {}

juce::File PresetManager::folder() const
{
    return acna::userpaths::presets (kProduct);
}

juce::StringArray PresetManager::listUserPresets() const
{
    juce::StringArray names;

    for (const auto& f : folder().findChildFiles (juce::File::findFiles, false,
                                                  juce::String ("*") + kPresetExt))
        names.add (f.getFileNameWithoutExtension());

    names.sort (true);
    return names;
}

juce::String PresetManager::sanitiseName (const juce::String& name)
{
    auto n = name.trim();
    n = n.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-().");

    if (n.isEmpty())
        n = "Untitled";

    return n.substring (0, 64);
}

juce::File PresetManager::fileForName (const juce::String& name)
{
    return acna::userpaths::presets (kProduct)
        .getChildFile (sanitiseName (name) + kPresetExt);
}

bool PresetManager::saveUserPreset (const juce::String& name, juce::String& error)
{
    const auto file = fileForName (name);
    file.getParentDirectory().createDirectory();

    juce::MemoryBlock state;
    owner.getStateInformation (state);

    if (! file.replaceWithData (state.getData(), state.getSize()))
    {
        error = "Could not write " + file.getFullPathName();
        return false;
    }

    error.clear();
    return true;
}

bool PresetManager::loadUserPreset (const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "Preset not found.";
        return false;
    }

    juce::MemoryBlock state;
    if (! file.loadFileAsData (state) || state.getSize() == 0)
    {
        error = "Could not read the preset.";
        return false;
    }

    owner.setStateInformation (state.getData(), (int) state.getSize());
    error.clear();
    return true;
}

bool PresetManager::deleteUserPreset (const juce::File& file)
{
    return file.existsAsFile() && file.deleteFile();
}

} // namespace acna::automod
