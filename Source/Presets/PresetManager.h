#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class PresetManager
{
public:
    PresetManager (juce::AudioProcessorValueTreeState& apvts);

    void savePreset (const juce::String& name);
    void loadPreset (const juce::String& name);
    juce::StringArray getPresetList() const;
    juce::File getPresetsDirectory() const;

private:
    juce::AudioProcessorValueTreeState& apvts;
};
