#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

class EngineDrumKitEditor : public juce::AudioProcessorEditor
{
public:
    explicit EngineDrumKitEditor (EngineDrumKitProcessor&);
    ~EngineDrumKitEditor() override;

    void resized() override;

private:
    EngineDrumKitProcessor& processor;
    std::unique_ptr<juce::WebBrowserComponent> webView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EngineDrumKitEditor)
};
