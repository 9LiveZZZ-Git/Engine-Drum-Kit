#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP/DrumSynthesiser.h"
#include "DSP/PadBus.h"
#include "DSP/PadParams.h"
#include "DSP/Effects/MasterEffects.h"
#include "Presets/PresetManager.h"

class EngineDrumKitProcessor : public juce::AudioProcessor
{
public:
    EngineDrumKitProcessor();
    ~EngineDrumKitProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Engine Drum Kit"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    DrumSynthesiser& getSynthesiser() { return synthesiser; }
    PresetManager& getPresetManager() { return presetManager; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    DrumSynthesiser synthesiser;
    PadBus padBuses[DrumSynthesiser::NumPads];
    MasterEffects masterEffects;
    PresetManager presetManager;

    // Send buses for reverb/delay
    juce::AudioBuffer<float> reverbSendBus;
    juce::AudioBuffer<float> delaySendBus;

    // Cached raw parameter pointers for audio-thread access
    PadParams padParams[DrumSynthesiser::NumPads];

    // Master parameter pointers
    std::atomic<float>* masterLevel = nullptr;
    std::atomic<float>* masterCompThresh = nullptr;
    std::atomic<float>* masterCompRatio = nullptr;
    std::atomic<float>* masterCompAttack = nullptr;
    std::atomic<float>* masterCompRelease = nullptr;
    std::atomic<float>* masterReverbSize = nullptr;
    std::atomic<float>* masterReverbDamp = nullptr;
    std::atomic<float>* masterReverbMix = nullptr;
    std::atomic<float>* masterDelayTime = nullptr;
    std::atomic<float>* masterDelayFeedback = nullptr;
    std::atomic<float>* masterDelayMix = nullptr;
    std::atomic<float>* masterLimiterCeiling = nullptr;
    std::atomic<float>* masterEqLow = nullptr;
    std::atomic<float>* masterEqMid = nullptr;
    std::atomic<float>* masterEqHigh = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EngineDrumKitProcessor)
};
