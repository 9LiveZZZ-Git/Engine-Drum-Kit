#include "PresetManager.h"

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& a) : apvts (a) {}

juce::File PresetManager::getPresetsDirectory() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("EngineDrumKit").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

void PresetManager::savePreset (const juce::String& name)
{
    auto file = getPresetsDirectory().getChildFile (name + ".xml");
    if (auto xml = apvts.copyState().createXml())
        xml->writeTo (file);
}

void PresetManager::loadPreset (const juce::String& name)
{
    auto file = getPresetsDirectory().getChildFile (name + ".xml");
    if (auto xml = juce::XmlDocument::parse (file))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::StringArray PresetManager::getPresetList() const
{
    juce::StringArray list;
    for (auto& f : getPresetsDirectory().findChildFiles (juce::File::findFiles, false, "*.xml"))
        list.add (f.getFileNameWithoutExtension());
    return list;
}
